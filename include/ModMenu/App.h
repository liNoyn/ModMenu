#pragma once
#include <Windows.h>
#include <nlohmann/json.hpp>
#include <atomic>
#include <filesystem>
#include <format>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace be {
namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;
extern HMODULE module;
fs::path directory();
std::string utf8(std::wstring_view);
std::wstring wide(std::string_view);
std::string readFile(fs::path const&);
bool writeFile(fs::path const&, std::string const&, std::string& error);
bool contained(fs::path const& base, fs::path const& child);
std::string lower(std::string);
namespace log {
void write(char const* level, std::string const& text);
template<class... A> void info(std::format_string<A...> f, A&&... a) { write("INFO", std::format(f, std::forward<A>(a)...)); }
template<class... A> void warn(std::format_string<A...> f, A&&... a) { write("WARN", std::format(f, std::forward<A>(a)...)); }
template<class... A> void error(std::format_string<A...> f, A&&... a) { write("ERROR", std::format(f, std::forward<A>(a)...)); }
}
// A chat command offered as a button on the details page. Detected commands
// (registered with LeviLamina) are typed for the player to finish; listed
// ones are sent as they are.
struct Command { std::string command, label, description; bool detected{}; };
struct UpdateSource {
    enum class Kind { Auto, None, GitHub, Lip, CurseForge, Url } kind{Kind::Auto};
    std::string target;
    bool sameMinor{};
};
struct Mod {
    std::string id, name, manifestName, version, author, description, license, parent, type, readme;
    std::string platform, tooth;
    std::vector<std::string> dependencies, contributors;
    std::map<std::string,std::string> links;
    fs::path folder, manifest, icon;
    Json metadata;
    Json open;          // "open": press the mod's own menu hotkey
    Json configFiles;   // array of file descriptions from "config"
    std::vector<Command> commands;
    std::vector<fs::path> configs;
    UpdateSource update;
    bool enabled{}, loaded{}, library{}, self{}, deprecated{}, configDisabled{}, iconIsLocal{};
    std::string iconUrl;   // preferred remote icon, used before the catalogue's
};
struct Preferences {
    bool libraries{}, disabled{true}, unloaded{true}, searchDescriptions{true};
    bool badges{true}, reverse{}, remember{true};
    bool extras{};   // keys, commands and the like on the details page
    bool updateFirst{};
    int fallbackKey{};
    double scale{1.0};
    std::string selected;
    std::string language{"auto"};
    std::string curseforgeKey;
    void load(fs::path const&);
    void save(fs::path const&) const;
};
std::vector<Mod> scan(fs::path const& mods, fs::path const& self);
// Merges metadata (manifest "modmenu" block, modmenu.json, adapters, runtime API).
void applyMetadata(Mod&, Json const&);
// Resolves dotted ("a.b.0") or JSON pointer ("/a/b/0") keys to dotted form.
std::string dottedKey(std::string const&);
Json* findKey(Json& root, std::string const& dotted);
namespace net {
// HTTPS GET. Returns the body when the server answers 200, otherwise empty.
std::string get(std::string const& url, std::wstring const& headers = {}, std::size_t limit = 4 * 1024 * 1024, unsigned* status = nullptr);
}
namespace assets {
void request(std::vector<Mod> const&);
void apply(std::vector<Mod>&);
// LeviMC detail data for update checks (versions, page URL); empty on failure.
Json detail(std::string const& tooth);
bool normalizeImage(std::string const& bytes, fs::path const& target, unsigned maxSide);
}
std::vector<std::size_t> filter(std::vector<Mod> const&, std::string query, Preferences const&);
bool setEnabled(Mod const&, bool enabled, std::string& error);
enum class DependencyState { Enabled, Disabled, Missing };
DependencyState dependencyState(std::vector<Mod> const&, std::string const&);
struct PendingChange {Mod mod;bool original{},desired{};std::string manifestText;};
bool changeEnabled(Mod const&, bool, std::map<std::string,PendingChange>&,std::string&);
bool undoChanges(std::map<std::string,PendingChange>&,std::string&);
struct ConfigDocument {
    fs::path path;
    std::string original;
    Json draft;
    Json spec;              // the file's description from "config", or null
    std::string error;
    bool dirty{}, restartRequired{true};
};
std::vector<ConfigDocument> openConfigs(Mod const&);
bool saveConfigs(std::vector<ConfigDocument>&, std::string& message);
// Version strings: numeric parts compared as numbers, pre-releases sort below releases.
int compareVersions(std::string const&, std::string const&);
bool sameMinor(std::string const&, std::string const&);
struct Update { std::string version, url, error; bool newer{}; };
Update checkUpdate(Mod const&, std::string const& curseforgeKey = {});
namespace ui {
// Screen pixels per GUI pixel, a whole number as in Java Edition.
int guiScale(float height);
void requestOpen(std::string mod = {}, bool config = false);
void close();
void toggle();
bool isOpen();
bool needsFrame();
bool blocksInput();
// While a key is being assigned, keys and mouse buttons go here instead of the menu. Under the drawing lock.
bool capturesKeys();
void feedKey(unsigned vk, bool down);
void cancelKeys();
void draw(float width, float height);
void deviceLost();
void abort();
}
namespace native {
bool installMenuEntry();
bool hasNativeSession();
void menuApplied(bool open);
void setOverlayAvailable(bool available);
std::string menuStatus();
bool needsFallback();
}
namespace graphics {
bool install();
void* image(fs::path const&);
void forget(fs::path const&);
// Records text about to be drawn so missing characters are added to the font.
void noteText(std::string_view);
// The pixel font one GUI scale down, when it is loaded (an ImFont).
void* smallFont();
}
}
