#include "ModMenu/LLCAPI.h"
#include "ModMenu/I18n.h"
#include "llcapi/conventions.h"
#include "llcapi/llcapi.h"
#include "llcapi/keys.h"
#include <cstring>
#include <thread>

namespace be::hub {
namespace {
using api::Option;
using Kind = Option::Kind;

std::mutex mutex;
struct Shared {
    std::optional<api::Screen> screen;
    std::optional<api::Category> keys;
};
// They are asked for several times a frame.
struct {
    std::string mod;
    ULONGLONG until{};
    Shared shared;
} cache;
void forget() {
    std::lock_guard lock(mutex);
    cache.until = 0;
}

std::string text(char const* value) { return value ? value : ""; }
// The namespace the LeviLamina C API gives a mod: lower case, '_' for everything unusual.
std::string prefixOf(std::string const& mod) {
    std::string result;
    for (char c : mod) {
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        bool usual = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-';
        result += usual ? c : '_';
    }
    return result + ":";
}
// Keys are labelled "My Mod: open" for lists of all mods; on the mod's own page the name is left out.
std::string ownLabel(std::string const& label, std::string const& mod) {
    auto colon = label.find(": ");
    if (colon == label.npos) return label;
    auto bare = [](std::string_view s) {
        std::string result;
        for (char c : s) if (c != ' ') result += c;
        return lower(result);
    };
    return bare(std::string_view(label).substr(0, colon)) == bare(mod) ? label.substr(colon + 2) : label;
}

// "Light level: range" and its like are drawn as "range" under the heading "Light level",
// when at least three options begin the same way. Those without a heading come first.
void group(std::vector<Option>& options) {
    std::vector<std::string> order;
    std::map<std::string, int> count;
    auto prefix = [](std::string const& label, std::size_t& rest) -> std::string {
        auto narrow = label.find(':'), wide = label.find("\xEF\xBC\x9A");
        auto at = std::min(narrow, wide);
        if (at == label.npos || at == 0 || at > 48) return {};
        rest = at + (at == narrow ? 1 : 3);
        while (rest < label.size() && label[rest] == ' ') ++rest;
        auto end = label.find_last_not_of(' ', at - 1);
        return rest < label.size() && end != label.npos ? label.substr(0, end + 1) : std::string{};
    };
    std::size_t rest{};
    for (auto const& o : options)
        if (auto p = prefix(o.label, rest); !p.empty() && ++count[p] == 1) order.push_back(p);
    for (auto& o : options)
        if (auto p = prefix(o.label, rest); !p.empty() && count[p] >= 3) { o.group = p; o.label = o.label.substr(rest); }
    auto place = [&](Option const& o) { return o.group.empty() ? -1 : int(std::find(order.begin(), order.end(), o.group) - order.begin()); };
    std::stable_sort(options.begin(), options.end(), [&](auto const& a, auto const& b) { return place(a) < place(b); });
}

struct Settings { std::vector<api::Category> tabs; };
void readSetting(void* user, LLCAPISetting const* s) {
    if (s->flags & LLCAPI_SETTING_HIDDEN) return;
    Option o;
    o.hub = text(s->name);
    o.id = o.hub;
    o.label = text(s->label);
    o.tooltip = text(s->tooltip);
    switch (s->type) {
    case LLCAPI_VAL_BOOL: o.kind = Kind::Bool; break;
    case LLCAPI_VAL_INT:
        o.kind = Kind::Int;
        o.imin = std::int64_t(s->min);
        o.imax = std::int64_t(s->max);
        break;
    case LLCAPI_VAL_FLOAT:
        o.kind = Kind::Float;
        o.format = "%.2f";
        o.fmin = s->min;
        o.fmax = s->max;
        o.step = s->step;
        break;
    case LLCAPI_VAL_ENUM:
        o.kind = Kind::Enum;
        for (char const* p = s->choices; p && *p; p += std::strlen(p) + 1) o.choices.push_back(p);
        if (o.choices.empty()) return;
        break;
    case LLCAPI_VAL_STRING:
        o.kind = Kind::String;
        o.maxBytes = 1024;
        break;
    default: return;   // from a newer LeviLamina C API
    }
    auto& tabs = static_cast<Settings*>(user)->tabs;
    auto name = text(s->tab);
    auto tab = std::find_if(tabs.begin(), tabs.end(), [&](auto const& t) { return t.title == name; });
    if (tab == tabs.end()) tab = tabs.insert(tabs.end(), {name, name, {}});
    tab->options.push_back(std::move(o));
}

struct Keys {
    std::string prefix, mod;
    std::vector<Option> own, clashing, unbound;
};
void readKey(void* user, LLCAPIKey const* key) {
    auto& keys = *static_cast<Keys*>(user);
    if (!text(key->name).starts_with(keys.prefix)) return;
    Option o;
    o.kind = Kind::String;
    o.hub = text(key->name);
    o.id = "key/" + o.hub;
    o.label = ownLabel(text(key->label), keys.mod);
    o.isKey = true;
    o.value = text(key->keys);
    o.maxBytes = 256;
    (key->conflicts ? keys.clashing : o.value.empty() ? keys.unbound : keys.own).push_back(std::move(o));
}
void readClash(void* user, LLCAPIKey const* key) {
    auto& list = *static_cast<std::string*>(user);
    if (!list.empty()) list += " / ";
    list += text(key->label);
}

Shared build(std::string const& mod) {
    Shared result;
    auto const* hub = LLCAPI_Find(1);
    if (!hub) return result;
    auto prefix = prefixOf(mod);
    Settings settings;
    hub->readSettings(prefix.c_str(), readSetting, &settings);
    if (!settings.tabs.empty()) {
        result.screen = api::Screen{};
        for (auto& tab : settings.tabs) group(tab.options);
        result.screen->categories = std::move(settings.tabs);
    }

    Keys keys{prefix, mod, {}, {}, {}};
    hub->readKeys(readKey, &keys);
    if (keys.own.empty() && keys.clashing.empty() && keys.unbound.empty()) return result;
    group(keys.own);
    group(keys.unbound);
    api::Category tab{"llcapi-keys", i18n::tr("キー"), {}};
    // Keys that other mods use as well come first, under their own heading.
    if (!keys.clashing.empty()) {
        Option heading;
        heading.label = i18n::tr("他のMODと重なっているキー");
        tab.options.push_back(heading);
        for (auto& o : keys.clashing) {
            std::string others;
            if (LLCAPI_HAS(hub, readKeyConflicts)) hub->readKeyConflicts(o.hub.c_str(), readClash, &others);
            o.description = others;
            tab.options.push_back(std::move(o));
        }
        heading.label = i18n::tr("その他のキー");
        if (!keys.own.empty()) tab.options.push_back(heading);
    }
    for (auto& o : keys.own) tab.options.push_back(std::move(o));
    if (!keys.unbound.empty()) {
        Option heading;
        heading.label = i18n::tr("割り当てのないキー");
        tab.options.push_back(heading);
        for (auto& o : keys.unbound) tab.options.push_back(std::move(o));
    }
    if (result.screen) result.screen->categories.push_back(tab);
    result.keys = std::move(tab);
    return result;
}
std::uint32_t typeOf(Kind kind) {
    switch (kind) {
    case Kind::Bool: return LLCAPI_VAL_BOOL;
    case Kind::Int: return LLCAPI_VAL_INT;
    case Kind::Float: return LLCAPI_VAL_FLOAT;
    case Kind::Enum: return LLCAPI_VAL_ENUM;
    default: return LLCAPI_VAL_STRING;
    }
}
Shared shared(std::string const& mod) {
    {
        std::lock_guard lock(mutex);
        if (cache.mod == mod && GetTickCount64() < cache.until) return cache.shared;
    }
    auto built = build(mod);   // calls into the LeviLamina C API: not under the lock
    std::lock_guard lock(mutex);
    cache.mod = mod;
    cache.until = GetTickCount64() + 500;
    cache.shared = built;
    return built;
}
}

std::string keyNames(std::vector<unsigned> const& codes) {
    std::string result;
    for (auto code : codes) {
        char name[16];
        if (LLCAPI_KeyNameOf(int(code), name, sizeof(name))) result += (result.empty() ? "" : ",") + std::string(name);
    }
    return result;
}
std::optional<api::Screen> screen(std::string const& mod) { return shared(mod).screen; }
std::optional<api::Category> keys(std::string const& mod) { return shared(mod).keys; }
void share() {
    // ModMenu is loaded before the LeviLamina mods, and stays until the game ends.
    std::thread([] {
        for (int i = 0; i < 600; ++i, Sleep(500)) {
            auto const* hub = LLCAPI_Find(1);
            if (!hub) continue;
            LLCAPIMod self{};
            if (hub->open("ModMenu", MODMENU_VERSION, &self) != LLCAPI_OK) return;
            LLCAPIKey key = LLCAPI_ZERO_INIT(LLCAPIKey);
            key.name = "modmenu:open";
            key.label = "ModMenu: open";
            key.keys = "";
            key.onPress = [](void*) { ui::requestOpen(); };
            LLCAPIId id{};
            hub->addKey(self, &key, &id);
            log::info("Connected to the LeviLamina C API");
            return;
        }
    }).detach();
}
void getNumber(Option const& o, std::int64_t* integer, double* real) {
    auto const* hub = LLCAPI_Find(1);
    LLCAPIValue value = LLCAPI_ZERO_INIT(LLCAPIValue);
    if (!hub || hub->getSetting(o.hub.c_str(), &value) != LLCAPI_OK) return;
    if (integer) *integer = value.i;
    if (real) *real = value.f;
}
void setNumber(Option const& o, std::int64_t integer, double real) {
    auto const* hub = LLCAPI_Find(1);
    LLCAPIValue value = LLCAPI_ZERO_INIT(LLCAPIValue);
    value.type = typeOf(o.kind);
    value.i = integer;
    value.f = real;
    if (hub) hub->setSetting(o.hub.c_str(), &value);
}
void getText(Option const& o, std::string& result) {
    if (o.isKey) { result = o.value; return; }
    auto const* hub = LLCAPI_Find(1);
    std::vector<char> buffer(o.maxBytes, 0);
    LLCAPIValue value = LLCAPI_ZERO_INIT(LLCAPIValue);
    value.text = buffer.data();
    value.capacity = o.maxBytes;
    if (hub && hub->getSetting(o.hub.c_str(), &value) == LLCAPI_OK) result = buffer.data();
}
bool setText(Option const& o, std::string const& text) {
    auto const* hub = LLCAPI_Find(1);
    if (!hub) return false;
    if (o.isKey) {
        bool taken = hub->bindKey(o.hub.c_str(), text.c_str()) == LLCAPI_OK;
        forget();
        return taken;
    }
    std::string copy = text;
    LLCAPIValue value = LLCAPI_ZERO_INIT(LLCAPIValue);
    value.type = LLCAPI_VAL_STRING;
    value.text = copy.data();
    value.capacity = std::uint32_t(copy.size() + 1);
    return hub->setSetting(o.hub.c_str(), &value) == LLCAPI_OK;
}
void saved(std::string const& mod) {
    auto const* hub = LLCAPI_Find(1);
    auto name = prefixOf(mod);
    name.pop_back();
    if (hub) hub->notifySettingsSaved(name.c_str());
}
}
