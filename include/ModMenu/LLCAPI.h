#pragma once
#include "ModMenu/Api.h"

// Settings and keys that mods share through the LeviLamina C API (https://github.com/liNoyn/LeviLamina-C-API),
// shown like the screens registered through ModMenuApi. The LeviLamina C API is looked up when the
// menu needs it; without it there are simply no such screens.
namespace be::hub {
// From the settings of a mod, with a tab for its keys; nothing when it shares no settings.
std::optional<api::Screen> screen(std::string const& mod);
// The keys of a mod, also when it has a screen of its own. Those that clash with
// other mods come first; their description names the others.
std::optional<api::Category> keys(std::string const& mod);
// Virtual-key codes as the LeviLamina C API writes them: "LEFT_CONTROL,C".
std::string keyNames(std::vector<unsigned> const&);
// Offers "open ModMenu" to other mods as soon as the LeviLamina C API is there.
void share();
// For options with a LeviLamina C API name (Option::hub). A setting that is gone or refuses a
// value keeps what it has; that is not a fault of the screen.
void getNumber(api::Option const&, std::int64_t* integer, double* real);
void setNumber(api::Option const&, std::int64_t integer, double real);
void getText(api::Option const&, std::string&);
bool setText(api::Option const&, std::string const&);   // false: refused
void saved(std::string const& mod);
}
