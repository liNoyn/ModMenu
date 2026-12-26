#include "ModMenu/Api.h"
#include "ModMenu/Harness.h"
#include "ModMenu/I18n.h"
#include <MinHook.h>
#include <cstring>

namespace be::api {
namespace {
struct Entry {
    std::optional<Screen> screen;
    ModMenuActionFn external{};
    void* externalUser{};
    Json metadata;
    std::vector<Command> commands;
};
std::mutex mutex;
std::map<std::string, Entry> entries;   // key: lower-case manifest name

bool valid(char const* text) { return text && *text && std::strlen(text) < 4096; }
std::string text(char const* value) { return value ? std::string(value, strnlen(value, 4096)) : std::string{}; }
Entry& entry(char const* mod) { return entries[lower(text(mod))]; }
Category& category(Screen& s) {
    if (s.categories.empty()) s.categories.push_back({"general", {}, {}});
    return s.categories.back();
}
// Adds an option to the mod's open screen.
int add(char const* mod, Option option) {
    if (!valid(mod)) return 0;
    std::lock_guard lock(mutex);
    auto& e = entry(mod);
    if (!e.screen) e.screen = Screen{};
    auto& options = category(*e.screen).options;
    if (!option.id.empty())
        for (auto const& o : options) if (o.id == option.id) return 0;
    options.push_back(std::move(option));
    return 1;
}

// Structured exception handling cannot share a function with C++ objects
// that need unwinding, so each call goes through a plain helper.
int callGetBool(ModMenuGetBoolFn f, void* u, int* out) { __try { *out = f(u); return 1; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
int callSetBool(ModMenuSetBoolFn f, void* u, int v) { __try { f(u, v); return 1; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
int callGetInt(ModMenuGetIntFn f, void* u, int64_t* out) { __try { *out = f(u); return 1; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
int callSetInt(ModMenuSetIntFn f, void* u, int64_t v) { __try { f(u, v); return 1; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
int callGetFloat(ModMenuGetFloatFn f, void* u, double* out) { __try { *out = f(u); return 1; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
int callSetFloat(ModMenuSetFloatFn f, void* u, double v) { __try { f(u, v); return 1; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
int callGetString(ModMenuGetStringFn f, void* u, char* out, uint32_t cap) { __try { f(u, out, cap); return 1; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
int callSetString(ModMenuSetStringFn f, void* u, char const* v) { __try { f(u, v); return 1; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
int callAction(ModMenuActionFn f, void* u) { __try { f(u); return 1; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }

// ---- the exported table
int beginScreen(char const* mod, char const* title) {
    if (!valid(mod)) return 0;
    std::lock_guard lock(mutex);
    auto& e = entry(mod);
    e.screen = Screen{};
    e.screen->title = text(title);
    return 1;
}
int addCategory(char const* mod, char const* id, char const* title) {
    if (!valid(mod) || !valid(id)) return 0;
    std::lock_guard lock(mutex);
    auto& e = entry(mod);
    if (!e.screen) e.screen = Screen{};
    for (auto const& c : e.screen->categories) if (c.id == id) return 0;
    // An unused default tab is replaced by the first named one.
    if (e.screen->categories.size() == 1 && e.screen->categories[0].id == "general" && e.screen->categories[0].options.empty()) e.screen->categories.clear();
    e.screen->categories.push_back({text(id), valid(title) ? text(title) : text(id), {}});
    return 1;
}
int addHeader(char const* mod, char const* value) {
    Option o;
    o.kind = Option::Kind::Header;
    o.label = text(value);
    return add(mod, std::move(o));
}
int addBool(char const* mod, char const* id, char const* label, char const* tooltip, ModMenuGetBoolFn get, ModMenuSetBoolFn set, void* user) {
    if (!valid(id) || !get || !set) return 0;
    Option o{Option::Kind::Bool, text(id), valid(label) ? text(label) : text(id), text(tooltip)};
    o.getter = (void*)get; o.setter = (void*)set; o.user = user;
    return add(mod, std::move(o));
}
int addInt(char const* mod, char const* id, char const* label, char const* tooltip, int64_t min, int64_t max, ModMenuGetIntFn get, ModMenuSetIntFn set, void* user) {
    if (!valid(id) || !get || !set) return 0;
    Option o{Option::Kind::Int, text(id), valid(label) ? text(label) : text(id), text(tooltip)};
    o.imin = min; o.imax = max;
    o.getter = (void*)get; o.setter = (void*)set; o.user = user;
    return add(mod, std::move(o));
}
int addFloat(char const* mod, char const* id, char const* label, char const* tooltip, double min, double max, double step, char const* format, ModMenuGetFloatFn get, ModMenuSetFloatFn set, void* user) {
    if (!valid(id) || !get || !set || !(min <= max)) return 0;
    Option o{Option::Kind::Float, text(id), valid(label) ? text(label) : text(id), text(tooltip), valid(format) ? text(format) : "%.2f"};
    // Only one conversion, for a double, is accepted in the format.
    if (o.format.find('%') == std::string::npos || o.format.find("%s") != std::string::npos || o.format.find("%n") != std::string::npos) o.format = "%.2f";
    o.fmin = min; o.fmax = max; o.step = step;
    o.getter = (void*)get; o.setter = (void*)set; o.user = user;
    return add(mod, std::move(o));
}
int addString(char const* mod, char const* id, char const* label, char const* tooltip, uint32_t maxBytes, ModMenuGetStringFn get, ModMenuSetStringFn set, void* user) {
    if (!valid(id) || !get || !set) return 0;
    Option o{Option::Kind::String, text(id), valid(label) ? text(label) : text(id), text(tooltip)};
    o.maxBytes = std::clamp<std::uint32_t>(maxBytes ? maxBytes : 256, 2, 65536);
    o.getter = (void*)get; o.setter = (void*)set; o.user = user;
    return add(mod, std::move(o));
}
int addEnum(char const* mod, char const* id, char const* label, char const* tooltip, char const* choices, ModMenuGetIntFn get, ModMenuSetIntFn set, void* user) {
    if (!valid(id) || !choices || !get || !set) return 0;
    Option o{Option::Kind::Enum, text(id), valid(label) ? text(label) : text(id), text(tooltip)};
    for (char const* p = choices; *p && o.choices.size() < 256; p += std::strlen(p) + 1) o.choices.push_back(text(p));
    if (o.choices.empty()) return 0;
    o.getter = (void*)get; o.setter = (void*)set; o.user = user;
    return add(mod, std::move(o));
}
int addButton(char const* mod, char const* id, char const* label, char const* tooltip, ModMenuActionFn onClick, void* user) {
    if (!valid(id) || !onClick) return 0;
    Option o{Option::Kind::Button, text(id), valid(label) ? text(label) : text(id), text(tooltip)};
    o.getter = (void*)onClick; o.user = user;
    return add(mod, std::move(o));
}
int setOnSave(char const* mod, ModMenuActionFn onSave, void* user) {
    if (!valid(mod)) return 0;
    std::lock_guard lock(mutex);
    auto& e = entry(mod);
    if (!e.screen) e.screen = Screen{};
    e.screen->onSave = onSave;
    e.screen->saveUser = user;
    return 1;
}
int setExternalScreen(char const* mod, ModMenuActionFn open, void* user) {
    if (!valid(mod)) return 0;
    std::lock_guard lock(mutex);
    auto& e = entry(mod);
    e.external = open;
    e.externalUser = user;
    return 1;
}
int setMetadata(char const* mod, char const* json) {
    if (!valid(mod) || !json) return 0;
    auto parsed = Json::parse(json, nullptr, false);
    if (!parsed.is_object()) return 0;
    std::lock_guard lock(mutex);
    entry(mod).metadata.merge_patch(parsed);
    return 1;
}
int unregisterMod(char const* mod) {
    if (!valid(mod)) return 0;
    std::lock_guard lock(mutex);
    return entries.erase(lower(text(mod))) ? 1 : 0;
}
int openMenu(char const* mod, int openConfig) { ui::requestOpen(text(mod), openConfig != 0); return 1; }
int closeMenu() { ui::close(); return 1; }
int isMenuOpen() { return ui::isOpen() ? 1 : 0; }
int addCommand(char const* mod, char const* command, char const* label, char const* description) {
    if (!valid(mod) || !valid(command)) return 0;
    Command c{text(command), label ? Json(text(label)).dump() : "", description ? Json(text(description)).dump() : "", false};
    while (!c.command.empty() && c.command.front() == '/') c.command.erase(0, 1);
    if (c.command.empty()) return 0;
    std::lock_guard lock(mutex);
    auto& list = entry(mod).commands;
    for (auto& existing : list) if (existing.command == c.command) { existing = c; return 1; }
    list.push_back(std::move(c));
    return 1;
}
ModMenuApi const table{
    MODMENU_API_VERSION, sizeof(ModMenuApi),
    beginScreen, addCategory, addHeader, addBool, addInt, addFloat, addString, addEnum, addButton,
    setOnSave, setExternalScreen, setMetadata, unregisterMod, openMenu, closeMenu, isMenuOpen, addCommand,
};

// ---- LeviLamina command registrations
// LeviLamina 26.x: CommandHandle& CommandRegistrar::getOrCreateCommand(std::string const& name,
//   std::string const& description, CommandPermissionLevel, CommandFlag, std::weak_ptr<mod::Mod>)
// and std::string const& mod::Mod::getName() const. Both are exported by LeviLamina.dll.
constexpr char registrarSymbol[] =
    "?getOrCreateCommand@CommandRegistrar@command@ll@@QEAAAEAVCommandHandle@23@AEBV?$basic_string@DU?$char_traits@D@"
    "std@@V?$allocator@D@2@@std@@0W4CommandPermissionLevel@@UCommandFlag@@V?$weak_ptr@VMod@mod@ll@@@6@@Z";
constexpr char modNameSymbol[] = "?getName@Mod@mod@ll@@QEBAAEBV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@XZ";
// Arguments pass through untouched: the weak_ptr arrives as a pointer to the caller's copy.
using Registrar = void* (*)(void*, std::string const*, std::string const*, std::uintptr_t, std::uintptr_t, void*);
using ModName = std::string const& (*)(void const*);
Registrar originalRegistrar{};
ModName modName{};
void copyText(std::string const* from, char* to, std::size_t capacity) {
    auto n = from->size() < capacity - 1 ? from->size() : capacity - 1;
    std::memcpy(to, from->data(), n);
    to[n] = 0;
}
int readCommand(std::string const* name, std::string const* description, void* owner, char* nameOut, char* descriptionOut, char* modOut) {
    __try {
        copyText(name, nameOut, 256);
        copyText(description, descriptionOut, 512);
        void* mod = owner ? *static_cast<void**>(owner) : nullptr;  // weak_ptr: {object, control block}
        if (!mod || !modName) return 0;
        copyText(&modName(mod), modOut, 256);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
void* registrar(void* self, std::string const* name, std::string const* description, std::uintptr_t level, std::uintptr_t flag, void* owner) {
    char command[256], help[512], mod[256];
    if (readCommand(name, description, owner, command, help, mod) && *command && *mod) {
        try {
            std::lock_guard lock(mutex);
            auto& list = entries[lower(mod)].commands;
            bool known = false;
            for (auto const& c : list) known = known || c.command == command;
            if (!known) list.push_back({command, {}, *help ? Json(std::string(help)).dump() : "", true});
        } catch (...) {}
    }
    return originalRegistrar(self, name, description, level, flag, owner);
}
DWORD WINAPI watch(void*) {
    HMODULE leviLamina{};
    for (int i = 0; i < 1800 && !leviLamina; ++i) {   // LeviLamina may load after this menu
        leviLamina = GetModuleHandleW(L"LeviLamina.dll");
        if (!leviLamina) Sleep(100);
    }
    if (!leviLamina) return 0;
    auto target = reinterpret_cast<void*>(GetProcAddress(leviLamina, registrarSymbol));
    modName = reinterpret_cast<ModName>(GetProcAddress(leviLamina, modNameSymbol));
    if (!target || !modName) { log::info("LeviLamina command registrations are not readable in this version"); return 0; }
    auto status = MH_Initialize();
    if (status != MH_OK && status != MH_ERROR_ALREADY_INITIALIZED) return 0;
    if (MH_CreateHook(target, reinterpret_cast<void*>(&registrar), reinterpret_cast<void**>(&originalRegistrar)) != MH_OK || MH_EnableHook(target) != MH_OK) {
        log::warn("Could not watch LeviLamina command registrations");
        return 0;
    }
    log::info("Watching LeviLamina command registrations");
    return 0;
}
}

std::optional<Screen> screen(std::string const& mod) {
    std::lock_guard lock(mutex);
    auto it = entries.find(lower(mod));
    if (it == entries.end() || !it->second.screen) return std::nullopt;
    auto const& s = *it->second.screen;
    if (s.categories.empty() || std::all_of(s.categories.begin(), s.categories.end(), [](auto const& c) { return c.options.empty(); })) return std::nullopt;
    return s;
}
std::optional<Screen> shown(std::string const& mod) {
    if (auto registered = screen(mod)) return registered;
    return hub::screen(mod);
}
bool hasExternal(std::string const& mod) {
    std::lock_guard lock(mutex);
    auto it = entries.find(lower(mod));
    return it != entries.end() && it->second.external;
}
bool openExternal(std::string const& mod) {
    ModMenuActionFn f{};
    void* user{};
    {
        std::lock_guard lock(mutex);
        auto it = entries.find(lower(mod));
        if (it == entries.end() || !it->second.external) return false;
        f = it->second.external;
        user = it->second.externalUser;
    }
    if (callAction(f, user)) return true;
    log::warn("The menu of {} failed to open", mod);
    std::lock_guard lock(mutex);
    entries[lower(mod)].external = nullptr;
    return false;
}
Json metadata(std::string const& mod) {
    std::lock_guard lock(mutex);
    auto it = entries.find(lower(mod));
    return it == entries.end() ? Json() : it->second.metadata;
}
std::vector<Command> commands(std::string const& mod) {
    std::lock_guard lock(mutex);
    auto it = entries.find(lower(mod));
    return it == entries.end() ? std::vector<Command>{} : it->second.commands;
}
void markFailed(std::string const& mod) {
    std::lock_guard lock(mutex);
    auto it = entries.find(lower(mod));
    if (it != entries.end() && it->second.screen) it->second.screen->failed = true;
    log::warn("Settings screen of {} disabled after a fault", mod);
}
bool save(std::string const& mod) {
    auto s = screen(mod);
    if (!s) hub::saved(mod);
    if (!s || !s->onSave || s->failed) return true;
    if (callAction(s->onSave, s->saveUser)) return true;
    markFailed(mod);
    return false;
}
bool getBool(Option const& o, bool& v) { if (!o.hub.empty()) { std::int64_t i{}; hub::getNumber(o, &i, nullptr); v = i != 0; return true; } int r{}; if (!callGetBool((ModMenuGetBoolFn)o.getter, o.user, &r)) return false; v = r != 0; return true; }
bool setBool(Option const& o, bool v) { if (!o.hub.empty()) { hub::setNumber(o, v, 0); return true; } return callSetBool((ModMenuSetBoolFn)o.setter, o.user, v ? 1 : 0) != 0; }
bool getInt(Option const& o, std::int64_t& v) { if (!o.hub.empty()) { hub::getNumber(o, &v, nullptr); return true; } return callGetInt((ModMenuGetIntFn)o.getter, o.user, &v) != 0; }
bool setInt(Option const& o, std::int64_t v) { if (!o.hub.empty()) { hub::setNumber(o, v, 0); return true; } return callSetInt((ModMenuSetIntFn)o.setter, o.user, v) != 0; }
bool getFloat(Option const& o, double& v) { if (!o.hub.empty()) { hub::getNumber(o, nullptr, &v); return true; } return callGetFloat((ModMenuGetFloatFn)o.getter, o.user, &v) != 0; }
bool setFloat(Option const& o, double v) { if (!o.hub.empty()) { hub::setNumber(o, 0, v); return true; } return callSetFloat((ModMenuSetFloatFn)o.setter, o.user, v) != 0; }
bool getString(Option const& o, std::string& v) {
    if (!o.hub.empty()) { hub::getText(o, v); return true; }
    std::vector<char> buffer(o.maxBytes + 1, 0);
    if (!callGetString((ModMenuGetStringFn)o.getter, o.user, buffer.data(), o.maxBytes)) return false;
    buffer.back() = 0;
    v = buffer.data();
    return true;
}
bool setString(Option const& o, std::string const& v) { if (!o.hub.empty()) { hub::setText(o, v); return true; } return callSetString((ModMenuSetStringFn)o.setter, o.user, v.c_str()) != 0; }
bool click(Option const& o) { return callAction((ModMenuActionFn)o.getter, o.user) != 0; }
void watchLeviLaminaCommands() {
    if (auto thread = CreateThread(nullptr, 0, watch, nullptr, 0, nullptr)) CloseHandle(thread);
}
}

extern "C" __declspec(dllexport) ModMenuApi const* ModMenu_GetApi(uint32_t minVersion) {
    return minVersion <= MODMENU_API_VERSION ? &be::api::table : nullptr;
}
