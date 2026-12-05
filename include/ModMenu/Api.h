#pragma once
#include "ModMenu/App.h"
#include "ModMenuApi.h"
#include <functional>
#include <optional>

// Registrations made by other mods through ModMenuApi.
namespace be::api {
struct Option {
    enum class Kind { Header, Bool, Int, Float, String, Enum, Button } kind{};
    std::string id, label, tooltip, format;
    std::int64_t imin{}, imax{};
    double fmin{}, fmax{}, step{};
    std::uint32_t maxBytes{256};
    std::vector<std::string> choices;
    void* getter{};
    void* setter{};
    void* user{};
};
struct Category { std::string id, title; std::vector<Option> options; };
struct Screen {
    std::string title;
    std::vector<Category> categories;
    ModMenuActionFn onSave{};
    void* saveUser{};
    bool failed{};
};
// Copies of the current registrations, safe to use outside the lock.
std::optional<Screen> screen(std::string const& mod);
bool hasExternal(std::string const& mod);
bool openExternal(std::string const& mod);
Json metadata(std::string const& mod);
std::vector<Command> commands(std::string const& mod);
void markFailed(std::string const& mod);
bool save(std::string const& mod);
// Callbacks wrapped in structured exception handling. false: the callback faulted.
bool getBool(Option const&, bool&);
bool setBool(Option const&, bool);
bool getInt(Option const&, std::int64_t&);
bool setInt(Option const&, std::int64_t);
bool getFloat(Option const&, double&);
bool setFloat(Option const&, double);
bool getString(Option const&, std::string&);
bool setString(Option const&, std::string const&);
bool click(Option const&);
// Notes commands that mods register with LeviLamina (hooked when available).
void watchLeviLaminaCommands();
}
