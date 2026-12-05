// Catalogue data from LeviMC (the index lip and LeviLauncher use): icons,
// descriptions, licences, links and READMEs for mods that do not ship them.
//
// Icon order: the mod's own file (manifest/modmenu.json "icon", icon.png,
// assets/icon.png, ...), then the catalogue icon (SVG and WebP are converted
// to PNG here), then the GitHub avatar of the repository owner.
#include "ModMenu/App.h"
#include "ModMenu/I18n.h"
#include <objbase.h>
#include <thread>
#include <chrono>
#include <algorithm>
#include <cctype>
#include <cstring>

namespace be::assets {
namespace {
std::mutex mutex;
bool busy{};
std::map<std::string, Mod> completed;
std::mutex detailMutex;
std::map<std::string, Json> details;  // tooth key -> detail (null: unavailable)

fs::path cache() { return directory() / L"cache"; }
std::string field(Json const& j, char const* key) {
    auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string{};
}
// "https://github.com/Owner/Repo/" -> "github.com/owner/repo"
std::string toothKey(std::string tooth) {
    tooth = lower(tooth);
    for (auto prefix : {"https://", "http://"})
        if (tooth.starts_with(prefix)) tooth.erase(0, std::strlen(prefix));
    if (auto hash = tooth.find('#'); hash != std::string::npos) tooth.erase(hash);
    while (!tooth.empty() && tooth.back() == '/') tooth.pop_back();
    if (tooth.find('/') != std::string::npos && !tooth.starts_with("github.com/") && tooth.find('.') == std::string::npos) tooth = "github.com/" + tooth;
    return tooth;
}
// Same path with its original spelling (LeviMC URLs are case-sensitive).
std::string toothPath(std::string tooth) {
    auto key = lower(tooth);
    for (auto prefix : {"https://", "http://"})
        if (key.starts_with(prefix)) { tooth.erase(0, std::strlen(prefix)); key.erase(0, std::strlen(prefix)); }
    if (auto hash = tooth.find('#'); hash != std::string::npos) tooth.erase(hash);
    while (!tooth.empty() && tooth.back() == '/') tooth.pop_back();
    if (tooth.find('/') != std::string::npos && !key.starts_with("github.com/") && tooth.find('.') == std::string::npos) tooth = "github.com/" + tooth;
    return tooth;
}
std::wstring safeName(std::string key) {
    for (char& c : key) if (!std::isalnum((unsigned char)c) && c != '.' && c != '-') c = '_';
    return wide(key);
}
bool fresh(fs::path const& file, std::chrono::hours age) {
    std::error_code ec;
    auto time = fs::last_write_time(file, ec);
    return !ec && fs::file_time_type::clock::now() - time < age;
}
std::string ownerOf(std::string const& key) {
    if (!key.starts_with("github.com/")) return {};
    auto rest = key.substr(11);
    auto slash = rest.find('/');
    return slash == std::string::npos ? std::string{} : rest.substr(0, slash);
}
bool safePath(std::string const& path) {
    return !path.empty() && path.find("..") == std::string::npos
        && path.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._/") == std::string::npos;
}
Json loadIndex() {
    auto file = cache() / L"catalog.json";
    auto json = Json::parse(readFile(file), nullptr, false);
    if (!json.is_object() || !fresh(file, std::chrono::hours(24))) {
        auto downloaded = net::get("https://levimc.org/mods/index.json", {}, 16 * 1024 * 1024);
        auto parsed = Json::parse(downloaded, nullptr, false);
        if (parsed.is_object() && parsed.contains("mods") && parsed["mods"].is_array()) {
            json = std::move(parsed);
            std::string error;
            writeFile(file, downloaded, error);
        }
    }
    return json.is_object() && json.contains("mods") && json["mods"].is_array() ? json : Json();
}
// Picks the README for the display language from LeviMC's list.
std::string readmeFor(Json const& readmes) {
    if (!readmes.is_array() || readmes.empty()) return {};
    auto locale = i18n::locale();
    std::vector<std::string> wanted;
    if (locale == "ja_JP") wanted = {"ja", "ja-jp"};
    else if (locale == "zh_CN") wanted = {"zh-hans", "zh-cn", "zh", "zh-hant", "zh-tw"};
    wanted.insert(wanted.end(), {"en", "en-us", ""});
    for (auto const& lang : wanted)
        for (auto const& r : readmes)
            if (r.is_object() && lower(field(r, "lang")) == lang && !field(r, "text").empty()) return field(r, "text");
    for (auto const& r : readmes)
        if (r.is_object() && !field(r, "text").empty()) return field(r, "text");
    return {};
}
std::string clip(std::string text) {
    constexpr std::size_t limit = 60000;
    if (text.size() <= limit) return text;
    std::size_t end = limit;
    while (end && ((unsigned char)text[end] & 0xC0) == 0x80) --end;
    text.resize(end);
    return text + "\n\n...";
}
// Downloads an icon and stores it as a PNG. Falls back to the owner's avatar.
fs::path fetchIcon(std::string const& key, std::string const& url, std::string const& owner) {
    std::error_code ec;
    fs::create_directories(cache() / L"icons", ec);
    auto target = cache() / L"icons" / (safeName(key) + L".png");
    if (fresh(target, std::chrono::hours(24 * 7))) return target;
    bool stored = false;
    if (url.starts_with("https://")) stored = normalizeImage(net::get(url, L"Accept: image/png, image/webp, image/svg+xml, image/*\r\n", 8 * 1024 * 1024), target, 256);
    if (!stored && !owner.empty() && safePath(owner))
        stored = normalizeImage(net::get("https://avatars.githubusercontent.com/" + owner + "?s=160"), target, 256);
    if (!stored && !fs::is_regular_file(target, ec)) {
        log::warn("No icon for {}", key);
        return {};
    }
    return target;
}
}

Json detail(std::string const& tooth) {
    auto key = toothKey(tooth), path = toothPath(tooth);
    if (key.empty() || !safePath(path)) return {};
    {
        std::lock_guard lock(detailMutex);
        if (auto it = details.find(key); it != details.end()) return it->second;
    }
    std::error_code ec;
    fs::create_directories(cache() / L"details", ec);
    auto file = cache() / L"details" / (safeName(key) + L".json");
    auto json = Json::parse(readFile(file), nullptr, false);
    if (!json.is_object() || !fresh(file, std::chrono::hours(24))) {
        unsigned status{};
        auto body = net::get("https://levimc.org/mods/" + path + "/index.json", {}, 16 * 1024 * 1024, &status);
        auto parsed = Json::parse(body, nullptr, false);
        if (parsed.is_object()) {
            json = std::move(parsed);
            std::string error;
            writeFile(file, body, error);
        } else if (status == 404) json = Json();  // not on LeviMC
    }
    if (!json.is_object()) json = Json();
    std::lock_guard lock(detailMutex);
    details[key] = json;
    return json;
}

void request(std::vector<Mod> const& mods) {
    {
        std::lock_guard lock(mutex);
        if (busy) return;
        busy = true;
    }
    std::thread([mods] {
        auto com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        std::map<std::string, Mod> result;
        try {
            auto index = loadIndex();
            std::map<std::string, Json const*> byTooth;
            std::map<std::string, std::vector<Json const*>> byName;
            if (index.is_object())
                for (auto const& entry : index["mods"]) {
                    if (!entry.is_object()) continue;
                    if (auto t = toothKey(field(entry, "tooth")); !t.empty()) byTooth.try_emplace(t, &entry);
                    byName[lower(field(entry, "name"))].push_back(&entry);
                }
            for (auto const& mod : mods) {
                Mod extra;
                if (mod.self) {
                    // This menu documents itself; no catalogue lookup.
                    auto locale = i18n::locale();
                    auto name = locale == "ja_JP" ? L"README.ja-JP.md" : locale == "en_US" ? L"README.en-US.md" : L"README.md";
                    extra.readme = clip(readFile(mod.folder / name));
                    result.emplace(mod.id, std::move(extra));
                    continue;
                }
                auto key = toothKey(mod.tooth);
                Json const* entry = nullptr;
                if (!key.empty()) {
                    if (auto it = byTooth.find(key); it != byTooth.end()) entry = it->second;
                } else if (!mod.self) {
                    // A name alone can match an unrelated project: only a unique match counts.
                    for (auto const& name : {lower(mod.manifestName), lower(mod.id)})
                        if (auto it = byName.find(name); it != byName.end() && it->second.size() == 1) { entry = it->second.front(); break; }
                    if (entry) key = toothKey(field(*entry, "tooth"));
                }
                if (key.empty()) continue;
                // The detail page also covers projects missing from the index
                // (LeviLamina itself) and carries the READMEs.
                auto info = detail(entry ? field(*entry, "tooth") : mod.tooth);
                Json const& source = entry ? *entry : info;
                if (!source.is_object() && !info.is_object() && ownerOf(key).empty()) continue;
                auto pick = [&](char const* name) {
                    auto value = source.is_object() ? field(source, name) : std::string{};
                    return value.empty() && info.is_object() ? field(info, name) : value;
                };
                extra.description = pick("description");
                extra.license = pick("license");
                extra.author = pick("owner");
                if (auto page = pick("url"); page.starts_with("https://")) extra.links["levimc"] = page;
                if (key.starts_with("github.com/")) extra.links["source"] = "https://" + toothPath(entry ? field(*entry, "tooth") : mod.tooth);
                if (!mod.self && !mod.iconIsLocal) {
                    auto owner = pick("owner");
                    if (owner.empty()) owner = ownerOf(key);
                    extra.icon = mod.iconUrl.empty() ? fetchIcon(key, pick("icon"), owner) : fetchIcon(key + ".preferred", mod.iconUrl, owner);
                }
                if (info.is_object()) extra.readme = clip(readmeFor(info.value("readmes", Json())));
                if (extra.readme.empty() && key.starts_with("github.com/")) {
                    auto file = cache() / (safeName(key) + L".readme");
                    extra.readme = readFile(file);
                    if (extra.readme.empty() || !fresh(file, std::chrono::hours(24))) {
                        auto repo = toothPath(entry ? field(*entry, "tooth") : mod.tooth).substr(11);
                        if (safePath(repo)) {
                            auto text = net::get("https://raw.githubusercontent.com/" + repo + "/HEAD/README.md");
                            if (text.empty()) text = net::get("https://raw.githubusercontent.com/" + repo + "/HEAD/readme.md");
                            if (!text.empty()) {
                                extra.readme = clip(text);
                                std::string error;
                                writeFile(file, extra.readme, error);
                            }
                        }
                    }
                }
                {
                    std::lock_guard lock(mutex);
                    completed.insert_or_assign(mod.id, extra);
                }
                result.emplace(mod.id, std::move(extra));
            }
        } catch (std::exception const& error) {
            log::warn("Catalogue unavailable: {}", error.what());
        }
        if (SUCCEEDED(com)) CoUninitialize();
        std::lock_guard lock(mutex);
        for (auto& [id, extra] : result) completed.insert_or_assign(id, std::move(extra));
        busy = false;
    }).detach();
}

void apply(std::vector<Mod>& mods) {
    std::lock_guard lock(mutex);
    if (completed.empty()) return;
    for (auto& mod : mods)
        if (auto it = completed.find(mod.id); it != completed.end()) {
            auto const& extra = it->second;
            if (!extra.icon.empty() && !mod.iconIsLocal) {
                if (extra.icon != mod.icon) graphics::forget(extra.icon);
                mod.icon = extra.icon;
            }
            if (mod.description.empty()) mod.description = extra.description;
            if (mod.license.empty()) mod.license = extra.license;
            if (mod.author.empty()) mod.author = extra.author;
            if (mod.readme.empty()) mod.readme = extra.readme;
            for (auto const& [key, url] : extra.links) mod.links.try_emplace(key, url);
        }
}
}
