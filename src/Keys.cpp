#include "ModMenu/Keys.h"
#include "ModMenu/App.h"
#include <algorithm>
#include <cctype>
#include <thread>

namespace be::keys {
namespace {
std::string upper(std::string text) {
    for (char& c : text) c = char(std::toupper((unsigned char)c));
    return text;
}
std::string trim(std::string_view text) {
    auto begin = text.find_first_not_of(" \t");
    if (begin == std::string_view::npos) return {};
    auto end = text.find_last_not_of(" \t");
    return std::string(text.substr(begin, end - begin + 1));
}
struct Name { char const* name; unsigned short vk; };
constexpr Name names[] = {
    {"ESC", VK_ESCAPE}, {"ESCAPE", VK_ESCAPE}, {"SPACE", VK_SPACE}, {"ENTER", VK_RETURN}, {"RETURN", VK_RETURN},
    {"TAB", VK_TAB}, {"BACKSPACE", VK_BACK}, {"BACK", VK_BACK}, {"INSERT", VK_INSERT}, {"INS", VK_INSERT},
    {"DELETE", VK_DELETE}, {"DEL", VK_DELETE}, {"HOME", VK_HOME}, {"END", VK_END}, {"PAGEUP", VK_PRIOR},
    {"PGUP", VK_PRIOR}, {"PAGEDOWN", VK_NEXT}, {"PGDN", VK_NEXT}, {"LEFT", VK_LEFT}, {"RIGHT", VK_RIGHT},
    {"UP", VK_UP}, {"DOWN", VK_DOWN}, {"CAPSLOCK", VK_CAPITAL}, {"PAUSE", VK_PAUSE}, {"PRINTSCREEN", VK_SNAPSHOT},
    {"SCROLLLOCK", VK_SCROLL}, {"NUMLOCK", VK_NUMLOCK}, {"MOUSELEFT", VK_LBUTTON}, {"MOUSERIGHT", VK_RBUTTON},
    {"MOUSEMIDDLE", VK_MBUTTON}, {"MOUSESIDE1", VK_XBUTTON1}, {"MOUSESIDE2", VK_XBUTTON2}, {"MOUSE4", VK_XBUTTON1},
    {"MOUSE5", VK_XBUTTON2}, {"`", VK_OEM_3}, {"-", VK_OEM_MINUS}, {"=", VK_OEM_PLUS}, {"[", VK_OEM_4},
    {"]", VK_OEM_6}, {"\\", VK_OEM_5}, {";", VK_OEM_1}, {"'", VK_OEM_7}, {",", VK_OEM_COMMA}, {".", VK_OEM_PERIOD},
    {"/", VK_OEM_2}, {"NUMPADADD", VK_ADD}, {"NUMPADSUBTRACT", VK_SUBTRACT}, {"NUMPADMULTIPLY", VK_MULTIPLY},
    {"NUMPADDIVIDE", VK_DIVIDE}, {"NUMPADDECIMAL", VK_DECIMAL}, {"+", VK_OEM_PLUS}, {"PLUS", VK_OEM_PLUS},
    {"CTRL", VK_CONTROL}, {"CONTROL", VK_CONTROL}, {"ALT", VK_MENU}, {"SHIFT", VK_SHIFT},
};
bool keyFor(std::string const& token, unsigned short& vk) {
    auto u = upper(token);
    if (u.size() == 1 && ((u[0] >= 'A' && u[0] <= 'Z') || (u[0] >= '0' && u[0] <= '9'))) { vk = (unsigned short)u[0]; return true; }
    if (u.size() >= 2 && u[0] == 'F' && std::all_of(u.begin() + 1, u.end(), [](char c) { return std::isdigit((unsigned char)c); })) {
        int n = std::stoi(u.substr(1));
        if (n >= 1 && n <= 24) { vk = (unsigned short)(VK_F1 + n - 1); return true; }
    }
    if (u.starts_with("NUMPAD") && u.size() == 7 && std::isdigit((unsigned char)u[6])) { vk = (unsigned short)(VK_NUMPAD0 + (u[6] - '0')); return true; }
    if (u.starts_with("VK_") && u.size() > 3 && std::all_of(u.begin() + 3, u.end(), [](char c) { return std::isdigit((unsigned char)c); })) {
        int n = std::stoi(u.substr(3));
        if (n > 0 && n < 256) { vk = (unsigned short)n; return true; }
    }
    for (auto const& n : names) if (u == n.name) { vk = n.vk; return true; }
    return false;
}
bool mouse(unsigned short vk) { return vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON || vk == VK_XBUTTON1 || vk == VK_XBUTTON2; }
INPUT keyInput(unsigned short vk, bool down) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.wScan = WORD(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
    if (vk == VK_RMENU || vk == VK_RCONTROL || vk == VK_INSERT || vk == VK_DELETE || vk == VK_HOME || vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT
        || vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN || vk == VK_DIVIDE)
        in.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
    return in;
}
INPUT mouseInput(unsigned short vk, bool down) {
    INPUT in{};
    in.type = INPUT_MOUSE;
    switch (vk) {
    case VK_LBUTTON: in.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP; break;
    case VK_RBUTTON: in.mi.dwFlags = down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP; break;
    case VK_MBUTTON: in.mi.dwFlags = down ? MOUSEEVENTF_MIDDLEDOWN : MOUSEEVENTF_MIDDLEUP; break;
    default: in.mi.dwFlags = down ? MOUSEEVENTF_XDOWN : MOUSEEVENTF_XUP; in.mi.mouseData = vk == VK_XBUTTON1 ? XBUTTON1 : XBUTTON2; break;
    }
    return in;
}
void send(std::vector<INPUT>& inputs) {
    if (!inputs.empty()) SendInput(UINT(inputs.size()), inputs.data(), sizeof(INPUT));
}
void tap(unsigned short vk) {
    std::vector<INPUT> in{keyInput(vk, true)};
    send(in);
    Sleep(30);
    in = {keyInput(vk, false)};
    send(in);
}
}

bool parse(std::string_view text, Chord& chord) {
    chord = {};
    std::vector<std::string> parts;
    std::string current;
    // "+" separates parts; a trailing "+" (as in "Ctrl++") is the key itself.
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '+' && !trim(current).empty()) { parts.push_back(trim(current)); current.clear(); }
        else current += text[i];
    }
    if (!trim(current).empty()) parts.push_back(trim(current));
    if (parts.empty()) return false;
    std::string display;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        auto u = upper(parts[i]);
        unsigned short modifier = u == "CTRL" || u == "CONTROL" ? VK_CONTROL : u == "ALT" ? VK_MENU : u == "SHIFT" ? VK_SHIFT : u == "WIN" || u == "META" || u == "SUPER" ? VK_LWIN : 0;
        if (modifier && i + 1 < parts.size()) {
            if (std::find(chord.modifiers.begin(), chord.modifiers.end(), modifier) == chord.modifiers.end()) chord.modifiers.push_back(modifier);
            display += (modifier == VK_CONTROL ? "Ctrl" : modifier == VK_MENU ? "Alt" : modifier == VK_SHIFT ? "Shift" : "Win") + std::string("+");
            continue;
        }
        if (i + 1 != parts.size()) return false;           // two keys
        if (u == "NONE" || u == "NULL" || u.empty()) return false;
        if (!keyFor(parts[i], chord.key)) return false;
        display += parts[i].size() == 1 ? upper(parts[i]) : parts[i];
    }
    chord.text = display;
    return chord.key != 0;
}

void pressLater(Chord chord, unsigned delayMs) {
    std::thread([chord, delayMs] {
        Sleep(std::min(delayMs, 2000u));
        std::vector<INPUT> down, up;
        for (auto m : chord.modifiers) down.push_back(keyInput(m, true));
        down.push_back(mouse(chord.key) ? mouseInput(chord.key, true) : keyInput(chord.key, true));
        up.push_back(mouse(chord.key) ? mouseInput(chord.key, false) : keyInput(chord.key, false));
        for (auto it = chord.modifiers.rbegin(); it != chord.modifiers.rend(); ++it) up.push_back(keyInput(*it, false));
        send(down);
        Sleep(40);   // polling mods (GetAsyncKeyState) need the keys held for a moment
        send(up);
    }).detach();
}

void typeCommandLater(std::string command, bool sendIt, unsigned delayMs) {
    std::thread([command = std::move(command), sendIt, delayMs] {
        Sleep(std::min(delayMs, 2000u));
        // T opens the chat with the default controls; the slash is typed with the command.
        auto t = VkKeyScanW(L't');
        tap(t == -1 ? 'T' : (unsigned short)(t & 0xFF));
        Sleep(300);
        auto text = wide("/" + command);
        std::vector<INPUT> inputs;
        for (auto c : text) {
            INPUT in{};
            in.type = INPUT_KEYBOARD;
            in.ki.wScan = c;
            in.ki.dwFlags = KEYEVENTF_UNICODE;
            inputs.push_back(in);
            in.ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
            inputs.push_back(in);
        }
        send(inputs);
        if (sendIt) {
            Sleep(80);
            tap(VK_RETURN);
        }
    }).detach();
}
}
