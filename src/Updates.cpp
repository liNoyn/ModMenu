// Update checks. Sources: LeviMC (lip), GitHub Releases, CurseForge, or a
// JSON URL. Nothing is downloaded or installed; only the newest version and
// its page are reported.
#include "ModMenu/App.h"
#include "ModMenu/I18n.h"
#include <algorithm>
#include <cstring>

namespace be {
namespace {
Json parse(std::string const& text) { return Json::parse(text, nullptr, false); }
std::string field(Json const& j, char const* key) {
    auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string{};
}
bool validRepo(std::string const& repo) {
    return repo.find('/') != std::string::npos && repo.find("..") == std::string::npos
        && repo.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._/") == std::string::npos;
}
std::string repoOf(std::string target) {
    auto key = lower(target);
    for (auto prefix : {"https://", "http://"})
        if (key.starts_with(prefix)) { target.erase(0, std::strlen(prefix)); key.erase(0, std::strlen(prefix)); }
    if (key.starts_with("github.com/")) target.erase(0, 11);
    while (!target.empty() && target.back() == '/') target.pop_back();
    return target;
}
// Picks the newest of the candidate versions. With sameMinor, only versions
// that share the installed major.minor count (mods that follow the game).
struct Candidate { std::string version, url; };
void choose(Mod const& mod, bool sameMinorOnly, std::vector<Candidate> const& candidates, Update& update) {
    Candidate best;
    for (auto const& c : candidates) {
        if (c.version.empty()) continue;
        if (sameMinorOnly && !sameMinor(c.version, mod.version)) continue;
        if (best.version.empty() || compareVersions(c.version, best.version) > 0) best = c;
    }
    if (best.version.empty()) {
        update.error = sameMinorOnly ? i18n::tr("このバージョン系列の公開版が見つかりません。") : i18n::tr("公開されているバージョンが見つかりません。");
        return;
    }
    update.version = best.version;
    if (!best.url.empty()) update.url = best.url;
    update.newer = compareVersions(best.version, mod.version) > 0;
}
bool fromLip(Mod const& mod, std::string const& tooth, bool same, Update& update) {
    auto j = assets::detail(tooth);
    if (!j.is_object()) return false;
    update.url = field(j, "url");
    std::vector<Candidate> candidates;
    if (auto v = j.find("versions"); v != j.end() && v->is_array())
        for (auto const& entry : *v)
            if (entry.is_object() && !entry.value("prerelease", false)) candidates.push_back({field(entry, "version"), {}});
    if (candidates.empty() && j.contains("latest") && j["latest"].is_object()) candidates.push_back({field(j["latest"], "version"), {}});
    choose(mod, same, candidates, update);
    return true;
}
bool fromGitHub(Mod const& mod, std::string const& repo, bool same, Update& update) {
    if (!validRepo(repo)) return false;
    unsigned status{};
    auto j = parse(net::get("https://api.github.com/repos/" + repo + "/releases?per_page=30", {}, 8 * 1024 * 1024, &status));
    if (!j.is_array()) {
        update.error = status == 404 ? i18n::tr("GitHub に公開版がありません。") : status == 403 ? i18n::tr("GitHub の利用制限に達しました。しばらくしてから再度お試しください。") : i18n::tr("更新を確認できませんでした。");
        return true;
    }
    std::vector<Candidate> candidates;
    for (auto const& release : j)
        if (release.is_object() && !release.value("draft", false) && !release.value("prerelease", false))
            candidates.push_back({field(release, "tag_name"), field(release, "html_url")});
    update.url = "https://github.com/" + repo + "/releases";
    choose(mod, same, candidates, update);
    return true;
}
void fromCurseForge(Mod const& mod, std::string const& id, std::string key, Update& update) {
    if (key.empty()) {
        wchar_t buffer[256]{};
        if (GetEnvironmentVariableW(L"CURSEFORGE_API_KEY", buffer, 256)) key = utf8(buffer);
    }
    if (key.empty() || key.find_first_of("\r\n") != std::string::npos) {
        update.error = i18n::tr("CurseForge の確認には API キーが必要です（menu.json の curseforgeApiKey）。");
        return;
    }
    if (id.empty() || id.find_first_not_of("0123456789") != std::string::npos) { update.error = i18n::tr("更新元の指定が正しくありません。"); return; }
    auto j = parse(net::get("https://api.curseforge.com/v1/mods/" + id, L"x-api-key: " + wide(key) + L"\r\n"));
    if (!j.is_object() || !j.contains("data") || !j["data"].is_object()) { update.error = i18n::tr("更新を確認できませんでした。"); return; }
    auto const& data = j["data"];
    if (data.contains("links") && data["links"].is_object()) update.url = field(data["links"], "websiteUrl");
    // Files have no version field; take the first dotted number in the display name.
    std::vector<Candidate> candidates;
    if (auto files = data.find("latestFiles"); files != data.end() && files->is_array())
        for (auto const& file : *files) {
            auto name = field(file, "displayName");
            auto begin = name.find_first_of("0123456789");
            if (begin == std::string::npos) continue;
            auto end = name.find_first_not_of("0123456789.", begin);
            candidates.push_back({name.substr(begin, end == std::string::npos ? std::string::npos : end - begin), {}});
        }
    choose(mod, false, candidates, update);
}
void fromUrl(Mod const& mod, std::string const& url, bool same, Update& update) {
    auto j = parse(net::get(url));
    if (!j.is_object()) { update.error = i18n::tr("更新を確認できませんでした。"); return; }
    update.url = field(j, "url");
    std::vector<Candidate> candidates{{field(j, "version"), update.url}};
    if (auto v = j.find("versions"); v != j.end() && v->is_array())
        for (auto const& entry : *v) if (entry.is_string()) candidates.push_back({entry.get<std::string>(), {}});
    choose(mod, same, candidates, update);
}
}
Update checkUpdate(Mod const& mod, std::string const& curseforgeKey) {
    Update update;
    auto const& source = mod.update;
    using Kind = UpdateSource::Kind;
    switch (source.kind) {
    case Kind::None: update.error = i18n::tr("このMODは更新確認を行いません。"); return update;
    case Kind::Lip:
        if (!fromLip(mod, source.target, source.sameMinor, update) && update.error.empty()) update.error = i18n::tr("LeviMC の情報を取得できませんでした。");
        return update;
    case Kind::GitHub:
        if (!fromGitHub(mod, repoOf(source.target), source.sameMinor, update)) update.error = i18n::tr("更新元の指定が正しくありません。");
        return update;
    case Kind::CurseForge: fromCurseForge(mod, source.target, curseforgeKey, update); return update;
    case Kind::Url:
        if (!source.target.starts_with("https://")) { update.error = i18n::tr("更新元の指定が正しくありません。"); return update; }
        fromUrl(mod, source.target, source.sameMinor, update);
        return update;
    case Kind::Auto: break;
    }
    // Nothing declared: LeviMC first (it lists what launchers install), then
    // the GitHub repository behind the mod's source link.
    if (!mod.tooth.empty()) {
        if (fromLip(mod, mod.tooth, source.sameMinor, update)) return update;
        if (lower(mod.tooth).starts_with("github.com/") && fromGitHub(mod, repoOf(mod.tooth), source.sameMinor, update)) return update;
    }
    update.error = i18n::tr("更新元が登録されていません。");
    return update;
}
}
