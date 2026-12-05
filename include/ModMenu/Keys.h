#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace be::keys {
// A key combination such as "Alt+M", "Ctrl+Shift+F5", "MouseSide1" or "VK_120".
struct Chord {
    std::vector<unsigned short> modifiers;
    unsigned short key{};   // virtual-key code (VK_LBUTTON..VK_XBUTTON2 for mouse buttons)
    std::string text;       // normalised spelling for display
};
bool parse(std::string_view, Chord&);
// Presses the chord after delayMs, from a background thread, as real input.
void pressLater(Chord, unsigned delayMs);
// Opens the chat and types "/command". With send, Enter is pressed as well.
void typeCommandLater(std::string command, bool send, unsigned delayMs);
}
