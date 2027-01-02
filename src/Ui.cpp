// ModMenu screen.
//
// Visual language ("Classic"): a full-screen dimmed backdrop instead of a
// framed window, dark list wells with thin separators, centered title, stone
// buttons with a light top edge and a dark bottom edge (white outline and
// warm text on hover), drop-shadowed text, cycling "Label: value" buttons
// instead of switches, and dark tooltips with a violet edge. Status is shown
// by small flat labels under each name.
#include "ModMenu/App.h"
#include "ModMenu/I18n.h"
#include "ModMenu/Api.h"
#include "ModMenu/LLCAPI.h"
#include "ModMenu/Keys.h"
#include <shellapi.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <functional>
#include <set>
#include <sstream>
#include <thread>

namespace be::ui {
namespace {
#ifdef BE_PREVIEW
std::map<std::string, ImVec2> previewRows;
#endif

// ------------------------------------------------------------------ metrics
float unit = 1.f;
// Sizes are written for a button of 36, which is Java's 20 GUI pixels, and always
// come out as whole GUI pixels.
float s(float value) { return (value > 0 ? std::max(1.f, std::round(value * 20 / 36)) : std::round(value * 20 / 36)) * unit; }
// One GUI pixel.
float px() { return unit; }

// ------------------------------------------------------------------ look
namespace mc {
constexpr ImU32 rgb(unsigned hex, unsigned a = 255) { return IM_COL32((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF, a); }
inline ImVec4 v4(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

constexpr ImU32 White   = rgb(0xFFFFFF);
constexpr ImU32 Gray    = rgb(0xA8A8A8);
constexpr ImU32 Dim     = rgb(0x808080);
constexpr ImU32 Black   = rgb(0x000000);
constexpr ImU32 Warm    = rgb(0xFFFFA0); // hovered button text
constexpr ImU32 On      = rgb(0x55FF55);
constexpr ImU32 Off     = rgb(0xFF5555);
constexpr ImU32 Gold    = rgb(0xFFAA00);
constexpr ImU32 Link    = rgb(0x5C8DFF);
constexpr ImU32 Well    = rgb(0x000000, 125);
constexpr ImU32 Stone   = rgb(0x6C6C6C);
constexpr ImU32 StoneHi = rgb(0xAAAAAA);
constexpr ImU32 StoneLo = rgb(0x565656);

ImFont* inUse{};   // instead of the usual font, while the medium mod list is drawn
ImFont* font(int role) {
    if (inUse) return inUse;
    auto& fonts = ImGui::GetIO().Fonts->Fonts;
    return fonts.Size > 2 ? fonts[role] : fonts[0];   // the pixel font has only one form
}
ImFont* body() { return font(0); }
ImFont* large() { return font(1); }
ImFont* strong() { return font(2); }

ImU32 shade(ImU32 c, float k) {
    auto v = ImGui::ColorConvertU32ToFloat4(c);
    return ImGui::ColorConvertFloat4ToU32({v.x * k, v.y * k, v.z * k, v.w});
}

// Text with the classic offset shadow (a quarter of the text's brightness).
void say(ImDrawList* dl, ImFont* f, float size, ImVec2 p, ImU32 c, char const* text, float wrap = 0) {
    graphics::noteText(text);
    float o = std::max(1.f, std::round(px() * .5f)); // a light shadow: the letters are smooth
    dl->AddText(f, size, {p.x + o, p.y + o}, shade(c, .25f), text, nullptr, wrap);
    dl->AddText(f, size, p, c, text, nullptr, wrap);
}
void say(ImDrawList* dl, ImVec2 p, ImU32 c, std::string const& text, ImFont* f = nullptr) {
    f = f ? f : body();
    say(dl, f, f->FontSize, p, c, text.c_str());
}
ImVec2 measure(std::string const& text, ImFont* f = nullptr, float wrap = 0) {
    f = f ? f : body();
    return f->CalcTextSizeA(f->FontSize, FLT_MAX, wrap, text.c_str());
}
// Text placed by the layout (so it scrolls), with shadow.
void text(std::string const& value, ImU32 c = White, ImFont* f = nullptr, float wrap = -1) {
    f        = f ? f : body();
    float w  = wrap < 0 ? ImGui::GetContentRegionAvail().x : wrap;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 z = f->CalcTextSizeA(f->FontSize, FLT_MAX, w, value.c_str());
    say(ImGui::GetWindowDrawList(), f, f->FontSize, p, c, value.c_str(), w);
    ImGui::Dummy({std::max(z.x, 1.f), z.y});
}

std::string fit(ImFont* f, std::string value, float maxWidth) {
    if (auto nl = value.find('\n'); nl != std::string::npos) value.resize(nl);
    if (f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, value.c_str()).x <= maxWidth) return value;
    float dots = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, "...").x;
    while (!value.empty() && f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, value.c_str()).x + dots > maxWidth) {
        auto last = value.size() - 1;
        while (last && (static_cast<unsigned char>(value[last]) & 0xC0) == 0x80) --last;
        value.resize(last);
    }
    return value + "...";
}

void stone(ImDrawList* dl, ImVec2 a, ImVec2 b, bool hovered, bool enabled) {
    // Drawn after Java Edition's buttons (as in WorldAtlas and MiniHUD); no game texture is used.
    float o = px();
    dl->AddRectFilled(a, b, hovered ? White : Black);
    ImVec2 ia{a.x + o, a.y + o}, ib{b.x - o, b.y - o};
    if (ib.x <= ia.x || ib.y <= ia.y) return;
    if (!enabled) {
        dl->AddRectFilled(ia, ib, rgb(0x2C2C2C));
        dl->AddRectFilled({ia.x, ib.y - o}, ib, rgb(0x242424));
        return;
    }
    dl->AddRectFilled(ia, ib, hovered ? rgb(0x7C7C7C) : Stone);
    int w = int((ib.x - ia.x) / o), h = int((ib.y - ia.y) / o);
    if (w >= 12 && h >= 10) {   // the grain of the stone: the same few specks for the same size
        auto seed = unsigned(w) * 2654435761u + 12345u;
        for (int i = 0, n = std::min(48, w * h / 60); i < n; ++i) {
            seed    = seed * 1664525u + 1013904223u;
            float x = ia.x + o * float(1 + (seed >> 8) % unsigned(w - 6)), y = ia.y + o * float(1 + (seed >> 20) % unsigned(h - 4));
            dl->AddRectFilled({x, y}, {x + float(2 + ((seed >> 28) & 3)) * o, y + o}, (seed & 0x80) ? rgb(0xFFFFFF, 18) : rgb(0x000000, 22));
        }
    }
    dl->AddRectFilled(ia, {ib.x, ia.y + o}, StoneHi);
    dl->AddRectFilled(ia, {ia.x + o, ib.y}, StoneHi);
    dl->AddRectFilled({ia.x, ib.y - o * 2}, ib, StoneLo);
}

struct Hit { bool pressed, hovered, held; };
Hit hit(char const* id, ImVec2 size, bool enabled) {
    ImGui::PushID(id);
    ImGui::BeginDisabled(!enabled);
    bool pressed = ImGui::InvisibleButton("##hit", size);
    ImGui::EndDisabled();
    Hit h{pressed && enabled, enabled && ImGui::IsItemHovered(), enabled && ImGui::IsItemActive()};
    ImGui::PopID();
    if (h.hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return h;
}

float buttonHeight() { return px() * 20; }
float buttonWidth(std::string const& label) { return measure(label).x + s(36); }

bool button(char const* id, std::string const& label, ImVec2 size = {}, bool enabled = true, ImU32 ink = White) {
    if (size.x <= 0) size.x = buttonWidth(label);
    if (size.y <= 0) size.y = buttonHeight();
    ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + size.x, a.y + size.y};
    Hit    h = hit(id, size, enabled);
    auto*  dl = ImGui::GetWindowDrawList();
    stone(dl, a, b, h.hovered, enabled);
    auto   t  = fit(body(), label, size.x - s(12));
    ImVec2 ts = measure(t);
    ImVec2 tp{std::round(a.x + (size.x - ts.x) * .5f), std::round(a.y + (size.y - ts.y) * .5f + px() * .5f)};   // letters take the upper 7 of a line's 9 pixels
    if (!enabled) dl->AddText(tp, rgb(0xA0A0A0), t.c_str());
    else say(dl, body(), body()->FontSize, tp, ink, t.c_str());
    return h.pressed;
}

// "Label: value" button; the value keeps its own color.
bool cycle(char const* id, std::string const& label, std::string const& value, ImU32 valueInk, ImVec2 size = {}) {
    std::string prefix = label.empty() ? "" : label + ": ";
    if (size.x <= 0) size.x = buttonWidth(prefix + value);
    if (size.y <= 0) size.y = buttonHeight();
    ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + size.x, a.y + size.y};
    Hit    h = hit(id, size, true);
    auto*  dl = ImGui::GetWindowDrawList();
    stone(dl, a, b, h.hovered, true);
    float  w = measure(prefix + value).x;
    ImVec2 tp{std::round(a.x + (size.x - w) * .5f), std::round(a.y + (size.y - body()->FontSize) * .5f + px() * .5f)};
    say(dl, body(), body()->FontSize, tp, White, prefix.c_str());
    say(dl, body(), body()->FontSize, {tp.x + measure(prefix).x, tp.y}, valueInk, value.c_str());
    return h.pressed;
}

// Square button with a drawn glyph.
bool glyphButton(char const* id, float side, std::function<void(ImDrawList*, ImVec2, float, ImU32)> const& glyph, bool active = false) {
    ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + side, a.y + side};
    Hit    h = hit(id, {side, side}, true);
    auto*  dl = ImGui::GetWindowDrawList();
    stone(dl, a, b, h.hovered || active, true);
    glyph(dl, {(a.x + b.x) * .5f, (a.y + b.y) * .5f}, side, White);
    return h.pressed;
}
void funnel(ImDrawList* dl, ImVec2 c, float side, ImU32 ink) {
    float r = side * .26f;
    dl->AddTriangleFilled({c.x - r, c.y - r * .8f}, {c.x + r, c.y - r * .8f}, {c.x, c.y + r * .1f}, ink);
    dl->AddRectFilled({c.x - r * .18f, c.y}, {c.x + r * .18f, c.y + r * .9f}, ink);
}
void sliders(ImDrawList* dl, ImVec2 c, float side, ImU32 ink) {
    float r = side * .28f, t = px();
    for (int i = -1; i <= 1; ++i) {
        float y = c.y + i * r * .7f;
        dl->AddRectFilled({c.x - r, y - t * .5f}, {c.x + r, y + t * .5f}, ink);
        float k = c.x + (i == 0 ? r * .45f : -r * .35f);
        dl->AddRectFilled({k - t * 1.5f, y - t * 2}, {k + t * 1.5f, y + t * 2}, ink);
    }
}
void cross(ImDrawList* dl, ImVec2 c, float side, ImU32 ink) {
    float r = side * .2f;
    dl->AddLine({c.x - r, c.y - r}, {c.x + r, c.y + r}, ink, px() * 1.5f);
    dl->AddLine({c.x - r, c.y + r}, {c.x + r, c.y - r}, ink, px() * 1.5f);
}

bool field(char const* id, char* buffer, std::size_t size, char const* hint, float width, ImGuiInputTextFlags flags = 0) {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {s(8), (buttonHeight() - body()->FontSize) * .5f});
    ImGui::PushStyleColor(ImGuiCol_FrameBg, v4(Black));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, v4(Black));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, v4(Black));
    ImGui::PushStyleColor(ImGuiCol_Border, v4(Gray));
    ImGui::SetNextItemWidth(width);
    graphics::noteText(buffer);
    bool changed = ImGui::InputTextWithHint(id, hint, buffer, size, flags);
    if (ImGui::IsItemActive()) ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), White, 0, 0, px());
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar();
    return changed;
}

// Dark list area between a light and a dark rule, as lists in Java Edition.
void well(ImDrawList* dl, ImVec2 a, ImVec2 b) {
    float o = px();
    dl->AddRectFilled(a, b, Well);
    dl->AddRectFilled({a.x, a.y - o * 2}, {b.x, a.y - o}, rgb(0xFFFFFF, 51));
    dl->AddRectFilled({a.x, a.y - o}, {b.x, a.y}, rgb(0x000000, 191));
    dl->AddRectFilled({a.x, b.y}, {b.x, b.y + o}, rgb(0x000000, 191));
    dl->AddRectFilled({a.x, b.y + o}, {b.x, b.y + o * 2}, rgb(0xFFFFFF, 51));
}

void tooltip(std::string const& value) {
    if (value.empty() || !ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) return;
    graphics::noteText(value);
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(s(380));
    ImGui::TextUnformatted(value.c_str());
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
}

void applyStyle() {
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding = st.ChildRounding = st.FrameRounding = st.PopupRounding = st.ScrollbarRounding = st.GrabRounding = st.TabRounding = 0;
    st.WindowBorderSize = 0;
    st.ChildBorderSize  = 0;
    st.PopupBorderSize  = px();
    st.FrameBorderSize  = px();
    st.WindowPadding    = {s(10), s(8)};
    st.FramePadding     = {s(8), s(6)};
    st.ItemSpacing      = {s(6), s(6)};
    st.ItemInnerSpacing = {s(6), s(6)};
    st.CellPadding      = {s(4), s(2)};
    st.ScrollbarSize    = px() * 6;
    st.GrabMinSize      = s(12);
    ImVec4* c                        = st.Colors;
    c[ImGuiCol_Text]                 = v4(White);
    c[ImGuiCol_TextDisabled]         = v4(Dim);
    c[ImGuiCol_WindowBg]             = v4(rgb(0x101010, 240));
    c[ImGuiCol_ChildBg]              = {0, 0, 0, 0};
    c[ImGuiCol_PopupBg]              = v4(rgb(0x100010, 245));
    c[ImGuiCol_Border]               = v4(rgb(0x5000FF, 200));
    c[ImGuiCol_FrameBg]              = v4(Black);
    c[ImGuiCol_FrameBgHovered]       = v4(Black);
    c[ImGuiCol_FrameBgActive]        = v4(Black);
    c[ImGuiCol_ScrollbarBg]          = v4(Black);
    c[ImGuiCol_ScrollbarGrab]        = v4(rgb(0xA0A0A0));
    c[ImGuiCol_ScrollbarGrabHovered] = v4(rgb(0xC0C0C0));
    c[ImGuiCol_ScrollbarGrabActive]  = v4(rgb(0xC0C0C0));
    c[ImGuiCol_SliderGrab]           = v4(rgb(0xC6C6C6));
    c[ImGuiCol_SliderGrabActive]     = v4(White);
    c[ImGuiCol_CheckMark]            = v4(White);
    c[ImGuiCol_Header]               = v4(rgb(0xFFFFFF, 40));
    c[ImGuiCol_HeaderHovered]        = v4(rgb(0xFFFFFF, 60));
    c[ImGuiCol_HeaderActive]         = v4(rgb(0xFFFFFF, 80));
    c[ImGuiCol_TextSelectedBg]       = v4(rgb(0x3050FF, 160));
    c[ImGuiCol_NavHighlight]         = v4(White);
    c[ImGuiCol_ModalWindowDimBg]     = v4(rgb(0x000000, 170));
}
} // namespace mc

// ------------------------------------------------------------------ state
std::atomic<int>  command{};
std::atomic<bool> opened{};
Preferences       preferences;
bool              initialized{};
std::vector<Mod>  catalog;
std::string       selected, notice;
std::array<char, 256> query{};
enum class Page { Mods, Config, Preferences, Api } page{};
std::mutex                    openMutex;
std::string                   openTarget;
bool                          openTargetConfig{};
int                           apiCategory{};
bool                          apiKeysOnly{};   // the page shows the keys shared through the LeviLamina C API
std::map<std::string, std::string> apiText;
std::array<char, 128>         apiQuery{};
std::vector<ConfigDocument>   documents;
int                           documentIndex{};
std::mutex                    updateMutex;
std::map<std::string, Update> updates;
std::set<std::string>         updating;
bool                          askToggle{}, showFilters{};
bool focusSearch{};
std::string keyboardSelection;
std::atomic<bool> bulkChecking{};
std::map<std::string,PendingChange> pendingChanges;
float                         pendingScale{-1};

fs::path settingsPath() { return directory() / L"config" / L"menu.json"; }
void     persist() {
    preferences.selected = selected;
    preferences.save(settingsPath());
}
void refresh() {
    catalog = scan(directory().parent_path(), directory());
    for (auto& mod : catalog) {
        // Run-time registrations from other mods (ModMenuApi).
        applyMetadata(mod, api::metadata(mod.manifestName));
        for (auto& c : api::commands(mod.manifestName))
            if (std::none_of(mod.commands.begin(), mod.commands.end(), [&](auto const& x) { return x.command == c.command; })) mod.commands.push_back(c);
    }
#ifdef BE_PREVIEW
    if(GetEnvironmentVariableW(L"MODMENU_PREVIEW_SNAPSHOT_DATA",nullptr,0))for(auto& mod:catalog) {
        mod.loaded=mod.enabled;
        mod.readme=readFile(mod.folder/L"README.md");
    }
#endif
    assets::request(catalog);
    if (std::none_of(catalog.begin(), catalog.end(), [](auto const& mod) { return mod.id == selected; })) selected.clear();
    if (selected.empty()) {
        auto visible = filter(catalog, "", preferences);
        if (!visible.empty()) selected = catalog[visible.front()].id;
    }
}
Mod* selection() {
    for (auto& mod : catalog)
        if (mod.id == selected) return &mod;
    return nullptr;
}
void openUrl(std::string const& value) {
    if (value.starts_with("https://") || value.starts_with("http://")) ShellExecuteW(nullptr, L"open", wide(value).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
void openFolder(fs::path const& folder) { ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
std::string descriptionFor(Mod const& mod) {
    if(mod.description.empty())return i18n::tr("説明はありません。");
    return mod.self?i18n::tr(mod.description.c_str()):mod.description;
}
std::string linkLabel(std::string const& key) {
    if (key == "source" || key == "sources" || key == "repository") return i18n::tr("ソースコード");
    if (key == "issues") return i18n::tr("不具合の報告");
    if (key == "website" || key == "homepage") return i18n::tr("ウェブサイト");
    if (key == "discord") return "Discord";
    if (key == "levimc") return "LeviMC";
    if (key == "wiki" || key == "docs") return i18n::tr("ドキュメント");
    return key;
}
bool updateAvailable(Mod const& mod) {
    std::lock_guard lock(updateMutex);
    auto it = updates.find(mod.id);
    return it != updates.end() && it->second.newer;
}

std::vector<std::size_t> visibleMods() {
    auto indices=filter(catalog,query.data(),preferences);
    if(preferences.updateFirst) {
        std::set<std::string> available;
        {std::lock_guard lock(updateMutex);for(auto const& mod:catalog){auto it=updates.find(mod.id);if(it!=updates.end() && it->second.newer)available.insert(mod.id);}}
        std::stable_partition(indices.begin(),indices.end(),[&](auto i){return available.contains(catalog[i].id);});
    }
    return indices;
}
void checkAllUpdates() {
    if(bulkChecking.exchange(true))return;
    auto copies=catalog;
    std::thread([copies=std::move(copies),key=preferences.curseforgeKey] {
        for(auto const& mod:copies) {
            if(mod.update.kind==UpdateSource::Kind::None)continue;
            {std::lock_guard lock(updateMutex);if(!updating.insert(mod.id).second)continue;}
            Update result;try{result=checkUpdate(mod,key);}catch(...){result.error=i18n::tr("更新情報の取得に失敗しました。");}
            {std::lock_guard lock(updateMutex);updates[mod.id]=std::move(result);updating.erase(mod.id);}
        }
        bulkChecking=false;
    }).detach();
}

// ------------------------------------------------------------------ icon
ImU32 tileColor(std::string const& name) {
    static ImU32 const palette[] = {mc::rgb(0x2D6CDF), mc::rgb(0xC0392B), mc::rgb(0x27AE60), mc::rgb(0x8E44AD), mc::rgb(0xD35400), mc::rgb(0x16A085)};
    unsigned h = 2166136261u;
    for (unsigned char c : name) h = (h ^ c) * 16777619u;
    return palette[h % std::size(palette)];
}
void drawIcon(ImDrawList* dl, Mod const& mod, ImVec2 a, float side) {
    ImVec2 b{a.x + side, a.y + side};
    if (auto texture = graphics::image(mod.icon)) dl->AddImage((ImTextureID)(std::intptr_t)texture, a, b);
    else {
        dl->AddRectFilled(a, b, tileColor(mod.name));
        dl->AddRectFilled(a, {b.x, a.y + px()}, mc::rgb(0xFFFFFF, 70));
        dl->AddRectFilled({a.x, b.y - px() * 2}, b, mc::rgb(0x000000, 90));
        if (!mod.name.empty()) {
            unsigned    c   = 0;
            char const* beg = mod.name.c_str();
            int         n   = ImTextCharFromUtf8(&c, beg, beg + mod.name.size());
            std::string letter(beg, std::size_t(n > 0 ? n : 1));
            if (letter.size() == 1) letter[0] = char(std::toupper(static_cast<unsigned char>(letter[0])));
            ImFont* f  = mc::large();
            float   fs = mc::body()->FontSize * std::max(1.f, std::floor(side * .6f / mc::body()->FontSize));   // whole multiples
            ImVec2  ts = f->CalcTextSizeA(fs, FLT_MAX, 0, letter.c_str());
            mc::say(dl, f, fs, {a.x + (side - ts.x) * .5f, a.y + (side - ts.y) * .5f}, mc::White, letter.c_str());
        }
    }
    if (!mod.enabled) dl->AddRectFilled(a, b, mc::rgb(0x000000, 110));
}

// ------------------------------------------------------------------ tags
// Small flat labels under the name. Only what matters: an update, a disabled
// mod, and which loader/side it belongs to. "Not loaded" lives in the details.
struct Tag { std::string label; ImU32 fill, edge, ink; };
bool dependsOn(Mod const& mod, char const* name) {
    return std::any_of(mod.dependencies.begin(), mod.dependencies.end(), [&](auto const& d) { return _stricmp(d.c_str(), name) == 0; });
}
std::vector<Tag> tagsFor(Mod const& mod) {
    std::vector<Tag> out;
    if (updateAvailable(mod)) out.push_back({i18n::tr("更新:"), mc::rgb(0x3D7A2F), mc::rgb(0x274F1E), mc::White});
    if (!mod.enabled) out.push_back({i18n::tr("無効"), mc::rgb(0x8A3333), mc::rgb(0x5A2020), mc::White});
    if (mod.deprecated) out.push_back({i18n::tr("非推奨"), mc::rgb(0x6B5A2E), mc::rgb(0x46391C), mc::White});
    if (mod.type == "native" || dependsOn(mod, "LeviLamina")) out.push_back({"LeviLamina", mc::rgb(0x34599E), mc::rgb(0x223B69), mc::White});
    else if (mod.type == "preload-native") out.push_back({"PreLoader", mc::rgb(0x3E5F66), mc::rgb(0x293F44), mc::White});
    if (mod.library) out.push_back({i18n::tr("ライブラリ"), mc::rgb(0x4A4A4A), mc::rgb(0x2E2E2E), mc::rgb(0xD8D8D8)});
    if (mod.platform == "client") out.push_back({"Client", mc::rgb(0x4A4A4A), mc::rgb(0x2E2E2E), mc::rgb(0xD8D8D8)});
    else if (mod.platform == "server") out.push_back({"Server", mc::rgb(0x4A4A4A), mc::rgb(0x2E2E2E), mc::rgb(0xD8D8D8)});
    return out;
}
float tagSize() { return mc::body()->FontSize; }
float tagHeight() { return tagSize() + px() * 2; }
float tagWidth(Tag const& t) { return mc::body()->CalcTextSizeA(tagSize(), FLT_MAX, 0, t.label.c_str()).x + px() * 5; }
// Draws labels left to right from p; stops before maxX. Returns the x after the last one.
float drawTags(ImDrawList* dl, std::vector<Tag> const& tags, ImVec2 p, float maxX) {
    float x = std::round(p.x), y = std::round(p.y), size = tagSize(), h = tagHeight();
    for (auto const& t : tags) {
        float w = std::round(tagWidth(t));
        if (x + w > maxX) break;
        // Java's badges: a light outline without corners around a darker fill
        float o = px();
        dl->AddRectFilled({x + o, y}, {x + w - o, y + h}, t.fill);
        dl->AddRectFilled({x, y + o}, {x + w, y + h - o}, t.fill);
        dl->AddRectFilled({x + o, y + o}, {x + w - o, y + h - o}, t.edge);
        dl->AddText(mc::body(), size, {x + o * 3, y + o * 2}, t.ink, t.label.c_str());
        x += w + std::round(s(3));
    }
    return x;
}

// ------------------------------------------------------------------ option rows (settings pages)
struct Column { float x0{}, width{}; };
Column centered(float maxWidth) {
    float avail = ImGui::GetContentRegionAvail().x;
    float w     = std::min(avail, maxWidth);
    return {ImGui::GetCursorPosX() + (avail - w) * .5f, w};
}
Column nested(Column c, float by) { return {c.x0 + by, std::max(c.width - by, s(240))}; }

void groupTitle(Column const& c, std::string const& title, std::string const& description = {}) {
    ImGui::Dummy({0, s(8)});
    ImGui::SetCursorPosX(c.x0);
    mc::text(title, mc::Gold, mc::strong(), c.width);
    if (!description.empty()) {
        ImGui::SetCursorPosX(c.x0);
        mc::text(description, mc::Gray, nullptr, c.width);
    }
    ImGui::Dummy({0, s(2)});
}

// One option of a file: label on the left, control on the right, as Java's game rules. The description is the tooltip.
template <class F>
void optionRow(Column const& c, char const* id, std::string const& label, std::string const& description, std::string const& tip, F&& control) {
    ImGui::PushID(id);
    float ctrlW = std::min(px() * 150, c.width * .45f), textW = c.width - ctrlW - px() * 6;
    float y0    = ImGui::GetCursorPosY();
    ImGui::SetCursorPos({c.x0, y0 + std::round((mc::buttonHeight() - mc::body()->FontSize) * .5f + px() * .5f)});
    ImGui::BeginGroup();
    mc::text(label, mc::White, nullptr, textW);
    ImGui::EndGroup();
    mc::tooltip(description + (description.empty() || tip.empty() ? "" : "\n") + tip);
    float textBottom = ImGui::GetItemRectMax().y - ImGui::GetWindowPos().y + ImGui::GetScrollY();
    ImGui::SetCursorPos({c.x0 + c.width - ctrlW, y0});
    ImGui::BeginGroup();
    ImGui::SetNextItemWidth(ctrlW);
    control(ctrlW);
    ImGui::EndGroup();
    float bottom = std::max(textBottom, ImGui::GetItemRectMax().y - ImGui::GetWindowPos().y + ImGui::GetScrollY());
    ImGui::SetCursorPos({c.x0, bottom + px() * 5});
    ImGui::Dummy({c.width, 0});
    ImGui::PopID();
}

// The two columns of Java's options screens: buttons of 150 pixels with 10 between them; what does not fit takes both.
struct Grid {
    float left{}, y{};
    bool  second{};
    static float half() { return px() * 150; }
    static float whole() { return px() * 310; }
    static bool  fits(std::string const& text) { return mc::measure(text).x <= half() - px() * 8; }
    Grid() : left(std::round((ImGui::GetContentRegionAvail().x - whole()) * .5f)), y(ImGui::GetCursorPosY()) {}
    float next(bool wide) {   // puts the cursor there and gives the width
        if (wide && second) end();
        ImGui::SetCursorPos({left + (second ? half() + px() * 10 : 0), y});
        if (wide || second) { y += px() * 25; second = false; }
        else second = true;
        return wide ? whole() : half();
    }
    void end() {   // closes a row, so that something else can follow
        if (second) y += px() * 25, second = false;
        ImGui::SetCursorPos({left, y});
        ImGui::Dummy({0, 0});
        ImGui::SetCursorPos({left, y});
    }
};

bool onOff(char const* id, bool& value, float width, bool enabled = true) {
    if (!enabled) {
        mc::button(id, value ? i18n::tr("オン") : i18n::tr("オフ"), {width, 0}, false);
        return false;
    }
    if (mc::cycle(id, "", value ? i18n::tr("オン") : i18n::tr("オフ"), mc::White, {width, 0})) {
        value = !value;
        return true;
    }
    return false;
}

// Classic-looking inputs: black field, gray edge.
void pushInputStyle() {
    ImGui::PushStyleColor(ImGuiCol_Border, mc::v4(mc::Gray));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, mc::v4(mc::Black));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {s(8), (mc::buttonHeight() - mc::body()->FontSize) * .5f});
}
void popInputStyle() {
    if (ImGui::IsItemActive()) ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), mc::White, 0, 0, px());
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
}
// A slider like those of Java Edition.
bool slider(char const* id, double& v, double lo, double hi, char const* format, std::string const& name = {}) {
    bool typing = ImGui::TempInputIsActive(ImGui::GetID(id));   // Ctrl + click
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {s(8), (mc::buttonHeight() - mc::body()->FontSize) * .5f});
    ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, px() * 8);
    ImGui::PushStyleColor(ImGuiCol_Border, mc::v4(typing ? mc::Gray : mc::Black));
    if (!typing) for (auto c : {ImGuiCol_Text, ImGuiCol_SliderGrab, ImGuiCol_SliderGrabActive}) ImGui::PushStyleColor(c, ImVec4{});
    bool changed = ImGui::SliderScalar(id, ImGuiDataType_Double, &v, &lo, &hi, format);
    ImGui::PopStyleColor(typing ? 1 : 4);
    ImGui::PopStyleVar(2);
    if (!typing) {   // a dark button with a knob; the number lies over both
        auto*  dl = ImGui::GetWindowDrawList();
        ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        bool   hot = ImGui::IsItemHovered() || ImGui::IsItemActive();
        mc::stone(dl, a, b, false, false);
        float x = a.x + std::round((b.x - a.x - px() * 8) * float(hi > lo ? std::clamp((v - lo) / (hi - lo), 0., 1.) : 0));
        mc::stone(dl, {x, a.y}, {x + px() * 8, b.y}, hot, true);
        char number[64];
        std::snprintf(number, sizeof(number), format, v);
        std::string text = name.empty() ? number : name + ": " + number;
        ImVec2 z = mc::measure(text);
        mc::say(dl, {std::round((a.x + b.x - z.x) * .5f), std::round((a.y + b.y - z.y) * .5f + px() * .5f)}, mc::White, text);
    }
    return changed;
}

// "%d" for the slider above, which holds a double: "%d%%" becomes "%.0f%%".
std::string wholeFormat(std::string format) {
    for (std::size_t i = 0; i < format.size(); ++i) {
        if (format[i] != '%') continue;
        if (i + 1 < format.size() && format[i + 1] == '%') { ++i; continue; }
        std::size_t end = format.find_first_not_of("-+ #0123456789", i + 1);
        std::size_t type = format.find_first_not_of("hljzt", end);
        if (end == std::string::npos || type == std::string::npos || !std::strchr("diu", format[type])) return "%.0f";
        return format.replace(end, type - end + 1, ".0f");
    }
    return "%.0f";
}

// ------------------------------------------------------------------ JSON config editor
std::string translated(Json const& value) {
    if (value.is_string()) return value.get<std::string>();
    if (value.is_object()) {
        auto locale=i18n::locale();
        for (auto const& key : {locale,locale.substr(0,2),locale=="zh_CN"?std::string("zh_TW"):std::string("en_US"),std::string("en_US"),std::string("en"),std::string("ja_JP"),std::string("zh_CN"),std::string("zh_TW")})
            if (value.contains(key) && value[key].is_string()) return value[key].get<std::string>();
        for (auto const& field : value)
            if (field.is_string()) return field.get<std::string>();
    }
    return {};
}
// "showFps" / "show_fps" -> "Show fps"; the raw key stays in the tooltip.
std::string humanize(std::string const& key) {
    if (key.empty() || key[0] == '#') return key;
    std::string out;
    for (std::size_t i = 0; i < key.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(key[i]);
        if (c == '_' || c == '-') {
            out += ' ';
            continue;
        }
        if (std::isupper(c) && i > 0 && std::islower(static_cast<unsigned char>(key[i - 1]))) {
            out += ' ';
            out += char(std::tolower(c));
            continue;
        }
        out += char(c);
    }
    if (!out.empty() && static_cast<unsigned char>(out[0]) < 0x80) out[0] = char(std::toupper(static_cast<unsigned char>(out[0])));
    return out;
}
std::string lastSegment(std::string const& key) {
    auto dot = key.find_last_of('.');
    return dot == std::string::npos ? key : key.substr(dot + 1);
}
// Accepts a printf format with exactly one conversion of the expected kind.
std::string safeFormat(std::string const& format, bool integer) {
    std::string fallback = integer ? "%d" : "%.2f";
    int conversions = 0;
    for (std::size_t i = 0; i < format.size(); ++i) {
        if (format[i] != '%') continue;
        if (i + 1 < format.size() && format[i + 1] == '%') { ++i; continue; }
        std::size_t j = i + 1;
        while (j < format.size() && std::strchr("-+ #0123456789.", format[j])) ++j;
        if (j >= format.size()) return fallback;
        char type = format[j];
        if (integer ? !std::strchr("di", type) : !std::strchr("fFgGeE", type)) return fallback;
        ++conversions;
        i = j;
    }
    return conversions == 1 && format.size() < 64 ? format : fallback;
}

// What the editor knows about one file: option descriptions by key, hidden
// keys, and (while drawing "Other") the keys already shown by sections.
struct EditContext {
    std::map<std::string, Json> specs;
    std::vector<std::string> hidden;
    std::vector<std::string> listed;
    bool skipListed{};
};
bool under(std::string const& key, std::string const& prefix) {
    return prefix.empty() || key == prefix || (key.size() > prefix.size() && key.starts_with(prefix) && key[prefix.size()] == '.');
}
bool hiddenKey(EditContext const& ctx, std::string const& key) {
    return std::any_of(ctx.hidden.begin(), ctx.hidden.end(), [&](auto const& h) { return !h.empty() && under(key, h); });
}
bool listedKey(EditContext const& ctx, std::string const& key) {
    return std::any_of(ctx.listed.begin(), ctx.listed.end(), [&](auto const& l) { return under(key, l); });
}
// True when something under key would still be drawn.
bool visibleUnder(Json const& value, EditContext const& ctx, std::string const& key) {
    if (!key.empty() && hiddenKey(ctx, key)) return false;
    if (ctx.skipListed && !key.empty() && listedKey(ctx, key)) return false;
    if (!value.is_object() && !value.is_array()) return true;
    for (auto const& [name, child] : value.items())
        if (visibleUnder(child, ctx, key.empty() ? name : key + "." + name)) return true;
    return false;
}
std::string choiceLabel(Json const& choice) {
    if (choice.is_object()) {
        if (choice.contains("label")) if (auto t = translated(choice["label"]); !t.empty()) return t;
        if (choice.contains("value")) return choiceLabel(choice["value"]);
    }
    return choice.is_string() ? choice.get<std::string>() : choice.dump();
}
Json choiceValue(Json const& choice) { return choice.is_object() && choice.contains("value") ? choice["value"] : choice; }

bool editValue(Column const& c, Json& value, EditContext const& ctx, std::string const& key, std::string label, int depth) {
    if (!key.empty() && hiddenKey(ctx, key)) return false;
    if (ctx.skipListed && !visibleUnder(value, ctx, key)) return false;
    if (depth > 12) {
        ImGui::SetCursorPosX(c.x0);
        mc::text(i18n::tr("階層が深いため、ファイルから直接編集してください。"), mc::Gray);
        return false;
    }
    Json spec = Json::object();
    if (auto it = ctx.specs.find(key); it != ctx.specs.end()) spec = it->second;
    label     = humanize(label);
    if (spec.contains("label"))
        if (auto name = translated(spec["label"]); !name.empty()) label = name;
    std::string description = spec.contains("description") ? translated(spec["description"]) : std::string{};
    bool        readOnly    = spec.value("readOnly", false);
    bool        changed     = false;
    ImGui::PushID(key.c_str());

    if (value.is_object() || value.is_array()) {
        Column inner = c;
        if (depth > 0) {
            groupTitle(c, value.is_array() ? label + "  [" + std::to_string(value.size()) + "]" : label, description);
            inner = nested(c, s(18));
        }
        if (value.empty()) {
            ImGui::SetCursorPosX(inner.x0 + s(8));
            mc::text(i18n::tr("(空)"), mc::Dim);
        }
        for (auto& [name, child] : value.items())
            changed = editValue(inner, child, ctx, key.empty() ? name : key + "." + name, value.is_array() ? "#" + name : name, depth + 1) || changed;
        ImGui::PopID();
        return changed;
    }

    optionRow(c, "row", label, description, key, [&](float width) {
        if (spec.contains("choices") && spec["choices"].is_array() && !spec["choices"].empty()) {
            // Choices cycle on click (right click goes back), like a classic options button.
            auto const& choices = spec["choices"];
            std::size_t current = choices.size();
            for (std::size_t i = 0; i < choices.size(); ++i)
                if (choiceValue(choices[i]) == value) current = i;
            std::string shown = current < choices.size() ? choiceLabel(choices[current]) : (value.is_string() ? value.get<std::string>() : value.dump());
            if (readOnly) mc::button("##ro", shown, {width, 0}, false);
            else {
                bool forward = mc::cycle("##choice", "", shown, mc::White, {width, 0});
                bool back    = ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
                if (forward || back) {
                    std::size_t base = current < choices.size() ? current : (back ? 0 : choices.size() - 1);
                    std::size_t next = back ? (base + choices.size() - 1) % choices.size() : (base + 1) % choices.size();
                    value   = choiceValue(choices[next]);
                    changed = true;
                }
            }
            return;
        }
        if (value.is_boolean()) {
            bool flag = value.get<bool>();
            if (onOff("##flag", flag, width, !readOnly)) {
                value   = flag;
                changed = true;
            }
            return;
        }
        ImGui::BeginDisabled(readOnly);
        if (value.is_number() && spec.contains("min") && spec.contains("max") && spec["min"].is_number() && spec["max"].is_number()) {
            double lo = spec["min"].get<double>(), hi = spec["max"].get<double>();
            double step = spec.contains("step") && spec["step"].is_number() ? spec["step"].get<double>() : 0;
            std::string format = spec.value("format", std::string{});
            // "%d%%" makes an integer slider; without a format the stored type decides.
            bool integer = format.empty() ? !value.is_number_float() && std::floor(step) == step : safeFormat(format, true) == format;
            double v = value.get<double>();
            ImGui::SetNextItemWidth(width);
            bool moved;
            if (integer) {
                double a = std::ceil(lo), b = std::floor(hi);
                v     = std::round(std::clamp(v, a, b));
                moved = slider("##number", v, a, b, wholeFormat(safeFormat(format, true)).c_str());
                v     = std::round(v);
            } else moved = slider("##number", v, lo, hi, safeFormat(format.empty() ? "%.3g" : format, false).c_str());
            if (moved) {
                if (step > 0) v = std::clamp(lo + std::round((v - lo) / step) * step, lo, hi);
                if (value.is_number_float()) value = v;
                else value = (std::int64_t)std::llround(v);
                changed = true;
            }
        } else {
            pushInputStyle();
            ImGui::SetNextItemWidth(width);
            if (value.is_number_unsigned()) {
                auto n = value.get<std::uint64_t>();
                if (ImGui::InputScalar("##number", ImGuiDataType_U64, &n)) { value = n; changed = true; }
            } else if (value.is_number_integer()) {
                auto n = value.get<std::int64_t>();
                if (ImGui::InputScalar("##number", ImGuiDataType_S64, &n)) { value = n; changed = true; }
            } else if (value.is_number_float()) {
                auto n = value.get<double>();
                if (ImGui::InputDouble("##number", &n, 0, 0, "%.6g")) { value = n; changed = true; }
            } else if (value.is_string()) {
                auto str = value.get<std::string>();
                if (str.size() > 60000) mc::text(i18n::tr("長いテキストのため、ファイルから編集してください。"), mc::Gray);
                else {
                    std::vector<char> buffer(std::max<std::size_t>(4096, str.size() + 256), 0);
                    std::memcpy(buffer.data(), str.data(), str.size());
                    graphics::noteText(str);
                    if (ImGui::InputText("##text", buffer.data(), buffer.size())) {
                        value   = std::string(buffer.data());
                        changed = true;
                    }
                }
            } else mc::text("null", mc::Dim);
            popInputStyle();
        }
        ImGui::EndDisabled();
    });
    ImGui::PopID();
    return changed;
}

// Draws one file: the author's sections in order, then "Other" for whatever
// they did not list (unless listedOnly), hiding the "hidden" keys.
bool editDocument(Column const& column, ConfigDocument& doc) {
    EditContext ctx;
    Json const& spec = doc.spec.is_object() ? doc.spec : Json::object();
    if (auto h = spec.find("hidden"); h != spec.end() && h->is_array())
        for (auto const& key : *h) if (key.is_string()) ctx.hidden.push_back(dottedKey(key.get<std::string>()));
    Json const* sections = spec.contains("sections") && spec["sections"].is_array() && !spec["sections"].empty() ? &spec["sections"] : nullptr;
    if (sections)
        for (auto const& section : *sections)
            if (section.is_object() && section.contains("options") && section["options"].is_array())
                for (auto const& option : section["options"]) {
                    Json o = option.is_string() ? Json{{"key", option.get<std::string>()}} : option;
                    if (!o.is_object() || !o.contains("key") || !o["key"].is_string()) continue;
                    auto key = dottedKey(o["key"].get<std::string>());
                    ctx.specs[key] = o;
                }
    bool changed = false;
    if (!sections) return editValue(column, doc.draft, ctx, "", "", 0);
    int index = 0;
    for (auto const& section : *sections) {
        if (!section.is_object()) continue;
        ImGui::PushID(index++);
        auto title = section.contains("title") ? translated(section["title"]) : std::string{};
        auto about = section.contains("description") ? translated(section["description"]) : std::string{};
        if (!title.empty() || !about.empty()) groupTitle(column, title, about);
        if (section.contains("options") && section["options"].is_array())
            for (auto const& option : section["options"]) {
                std::string key = option.is_string() ? option.get<std::string>() : option.is_object() ? option.value("key", std::string{}) : std::string{};
                key = dottedKey(key);
                if (key.empty()) continue;
                auto* value = findKey(doc.draft, key);
                if (!value) continue;
                ctx.listed.push_back(key);
                changed = editValue(column, *value, ctx, key, lastSegment(key), 1) || changed;
            }
        ImGui::PopID();
    }
    if (!spec.value("listedOnly", false)) {
        ctx.skipListed = true;
        if (visibleUnder(doc.draft, ctx, "")) {
            groupTitle(column, i18n::tr("その他"));
            changed = editValue(column, doc.draft, ctx, "", "", 0) || changed;
        }
    }
    return changed;
}

std::string documentTitle(Mod const& mod, ConfigDocument const& doc) {
    if (doc.spec.is_object() && doc.spec.contains("title"))
        if (auto t = translated(doc.spec["title"]); !t.empty()) return t;
    return utf8(doc.path.lexically_relative(mod.folder).filename().wstring());
}

void tabs(ImVec2 a, ImVec2 b, std::vector<std::string> const& names, int& current) {
    ImGui::SetCursorScreenPos(a);
    float x = a.x;
    for (std::size_t i = 0; i < names.size(); ++i) {
        float w = std::min(mc::buttonWidth(names[i]), s(240));
        if (x + w > b.x) break;
        ImGui::SetCursorScreenPos({x, a.y});
        ImGui::PushID(int(i));
        if (mc::button("##tab", names[i], {w, 0}, current != int(i))) current = int(i);
        ImGui::PopID();
        x += w + s(4);
    }
}

void configPage(ImVec2 a, ImVec2 b) {
    auto* mod = selection();
    auto* dl  = ImGui::GetWindowDrawList();
    float top = a.y;
    if (mod && documents.size() > 1) {
        // File tabs across the top; the current one is shown pressed (disabled).
        std::vector<std::string> names;
        for (auto const& d : documents) names.push_back(documentTitle(*mod, d) + (d.dirty ? " *" : ""));
        tabs(a, b, names, documentIndex);
        top += mc::buttonHeight() + s(10);
    }
    mc::well(dl, {a.x - s(16), top}, {b.x + s(16), b.y});
    ImGui::SetCursorScreenPos({a.x, top + s(6)});
    ImGui::BeginChild("options", {b.x - a.x, b.y - top - s(10)});
    Column column = centered(px() * 340);
    if (!mod) {
        ImGui::SetCursorPosX(column.x0);
        mc::text(i18n::tr("MODが見つかりません。"), mc::Gray);
    } else if (documents.empty()) {
        ImGui::SetCursorPosX(column.x0);
        mc::text(i18n::tr("このMODには編集できる設定ファイルがありません。"), mc::Gray);
    } else {
        auto& doc = documents[std::size_t(documentIndex)];
        ImGui::SetCursorPosX(column.x0);
        mc::text(utf8(doc.path.lexically_relative(mod->folder).wstring()), mc::Dim);
        if (!doc.error.empty()) {
            ImGui::SetCursorPosX(column.x0);
            mc::text(doc.error, mc::Off);
        } else doc.dirty = editDocument(column, doc) || doc.dirty;
    }
    ImGui::Dummy({0, s(10)});
    ImGui::EndChild();
}

std::optional<api::Screen> apiScreen(Mod const& mod) {
    if (!apiKeysOnly) return api::shown(mod.manifestName);
    auto keys = hub::keys(mod.manifestName);
    if (!keys) return std::nullopt;
    api::Screen screen;
    screen.categories.push_back(std::move(*keys));
    return screen;
}

// "LEFT_CONTROL,C" -> "Left Ctrl + C"
std::string prettyKeys(std::string const& chord) {
    if (chord.empty()) return i18n::tr("なし");
    std::string result;
    std::istringstream parts(chord);
    for (std::string part; std::getline(parts, part, ',');) {
        std::string side;
        if (part.starts_with("LEFT_") && part != "LEFT_BRACKET") { side = i18n::tr("左"); part.erase(0, 5); }
        else if (part.starts_with("RIGHT_") && part != "RIGHT_BRACKET") { side = i18n::tr("右"); part.erase(0, 6); }
        std::string name;
        if (part == "BUTTON_1") name = i18n::tr("左クリック");
        else if (part == "BUTTON_2") name = i18n::tr("右クリック");
        else if (part == "BUTTON_3") name = i18n::tr("中クリック");
        else if (part == "CONTROL") name = "Ctrl";
        else {
            if (part.starts_with("KP_")) part = "NUM " + part.substr(3);
            for (std::size_t i = 0; i < part.size(); ++i) {
                bool first = i == 0 || part[i - 1] == '_' || part[i - 1] == ' ';
                name += part[i] == '_' ? ' ' : first ? part[i] : char(std::tolower(static_cast<unsigned char>(part[i])));
            }
        }
        result += (result.empty() ? "" : " + ") + side + name;
    }
    return result;
}

// ------------------------------------------------------------------ assigning a key: the window procedure hands
// over what is pressed (feedKey) until everything is released again.
struct {
    std::string key;               // name in the LeviLamina C API, empty: nothing is being assigned
    std::vector<unsigned> chord;   // in the order they went down
    std::set<unsigned> held;
    bool done{}, cancelled{};
} capture;
void endCapture() { capture = {}; }

bool parseColor(std::string const& text, ImVec4& color) {
    if (text.size() != 7 && text.size() != 9) return false;
    if (text[0] != '#' || !std::all_of(text.begin() + 1, text.end(), [](unsigned char c) { return std::isxdigit(c); })) return false;
    auto v = std::stoul(text.substr(1), nullptr, 16);
    if (text.size() == 7) v |= 0xFF000000ul;
    color = {((v >> 16) & 0xFF) / 255.f, ((v >> 8) & 0xFF) / 255.f, (v & 0xFF) / 255.f, ((v >> 24) & 0xFF) / 255.f};
    return true;
}
std::string writeColor(ImVec4 const& c, bool alpha) {
    auto b = [](float v) { return unsigned(std::clamp(int(std::lround(v * 255)), 0, 255)); };
    return alpha ? std::format("#{:02X}{:02X}{:02X}{:02X}", b(c.w), b(c.x), b(c.y), b(c.z)) : std::format("#{:02X}{:02X}{:02X}", b(c.x), b(c.y), b(c.z));
}

// One step of a slider this wide would be many numbers: those are typed.
bool ranged(api::Option const& o) { return o.imin < o.imax && double(o.imax) - double(o.imin) <= 1000; }
// Drawn as one button with its name in it. The rest has its name on the left.
bool isButton(api::Option const& o) {
    using Kind = api::Option::Kind;
    return o.kind == Kind::Bool || o.kind == Kind::Enum || o.kind == Kind::Button || (o.kind == Kind::Int && ranged(o)) || (o.kind == Kind::Float && !(o.fmin == o.fmax && !o.hub.empty()));
}
// The longest text the button can get, so that it does not change its size with the value.
std::string longest(api::Option const& o) {
    using Kind = api::Option::Kind;
    if (o.kind == Kind::Button) return o.label;
    std::string value = o.kind == Kind::Bool ? i18n::tr("オフ") : "0000";
    for (auto const& c : o.choices) if (mc::measure(c).x > mc::measure(value).x) value = c;
    return o.label + ": " + value;
}

// The control of an option. false: a callback of the mod faulted.
bool apiControl(Mod const& mod, api::Option const& o, float width) {
    using Kind = api::Option::Kind;
    auto right = [&](float w) { ImGui::SetCursorPosX(ImGui::GetCursorPosX() + width - w); return w; };
    switch (o.kind) {
    case Kind::Bool: {
        bool v{};
        if (!api::getBool(o, v)) return false;
        return !mc::cycle("##b", o.label, v ? i18n::tr("オン") : i18n::tr("オフ"), mc::White, {width, 0}) || api::setBool(o, !v);
    }
    case Kind::Int: {
        std::int64_t v{};
        if (!api::getInt(o, v)) return false;
        bool moved;
        if (ranged(o)) {
            double d = double(v);
            ImGui::SetNextItemWidth(width);
            moved = slider("##i", d, double(o.imin), double(o.imax), "%.0f", o.label);
            v = std::clamp<std::int64_t>(std::llround(d), o.imin, o.imax);
        } else {
            ImGui::SetNextItemWidth(right(s(120)));
            pushInputStyle();
            moved = ImGui::InputScalar("##i", ImGuiDataType_S64, &v);
            popInputStyle();
            if (o.imin < o.imax) v = std::clamp(v, o.imin, o.imax);
        }
        return !moved || api::setInt(o, v);
    }
    case Kind::Float: {
        double v{};
        if (!api::getFloat(o, v)) return false;
        bool moved;
        if (o.fmin == o.fmax && !o.hub.empty()) {   // without limits
            ImGui::SetNextItemWidth(right(s(120)));
            pushInputStyle();
            moved = ImGui::InputScalar("##f", ImGuiDataType_Double, &v, nullptr, nullptr, "%.3f");
            popInputStyle();
        } else {
            ImGui::SetNextItemWidth(width);
            moved = slider("##f", v, o.fmin, o.fmax, safeFormat(o.format, false).c_str(), o.label);
            if (moved && o.step > 0) v = std::clamp(o.fmin + std::round((v - o.fmin) / o.step) * o.step, o.fmin, o.fmax);
        }
        return !moved || api::setFloat(o, v);
    }
    case Kind::Enum: {
        std::int64_t v{};
        if (!api::getInt(o, v)) return false;
        auto n = std::int64_t(o.choices.size());
        auto shown = v >= 0 && v < n ? o.choices[std::size_t(v)] : std::to_string(v);
        int step = mc::cycle("##e", o.label, shown, mc::White, {width, 0}) ? 1 : ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right) ? -1 : 0;
        std::string all = o.tooltip.empty() ? "" : o.tooltip + "\n";
        for (std::int64_t i = 0; i < n; ++i) all += (i ? "\n" : "") + std::string(i == v ? "> " : "   ") + o.choices[std::size_t(i)];
        mc::tooltip(all);
        return !step || api::setInt(o, ((v + step) % n + n) % n);
    }
    case Kind::Button: return !mc::button("##a", o.label, {width, 0}) || api::click(o);
    case Kind::String: {
        auto refuse = [&](bool taken) { notice = taken ? "" : i18n::tr("このキーは、ここからは変更できません。"); };
        if (o.isKey) {
            bool  active = capture.key == o.hub;
            float side = mc::buttonHeight(), w = width - side - s(4);
            if (active && capture.done) {
                auto chord = capture.cancelled ? std::string() : hub::keyNames(capture.chord);
                endCapture();
                if (!chord.empty()) refuse(hub::setText(o, chord));
            } else if (active) {
                auto now = hub::keyNames(capture.chord);
                mc::button("##key", "> " + (now.empty() ? prettyKeys(o.value) : prettyKeys(now)) + " <", {w, 0}, true, mc::rgb(0xFFFF55));   // as Java's key settings
            } else {
                if (mc::button("##key", prettyKeys(o.value), {w, 0}, true, !o.description.empty() ? mc::Off : mc::White)) {
                    capture = {};
                    capture.key = o.hub;
                    notice.clear();
                }
                mc::tooltip((o.description.empty() ? "" : i18n::tr("重複: ") + o.description + "\n") + i18n::tr("クリックしてキーを押す（Escで取り消し）"));
            }
            ImGui::SameLine(0, s(4));
            if (o.value.empty()) ImGui::Dummy({side, side});
            else {
                if (mc::glyphButton("clear", side, mc::cross)) refuse(hub::setText(o, ""));
                mc::tooltip(i18n::tr("割り当てを解除"));
            }
            return true;
        }
        auto&  text = apiText[mod.manifestName + "/" + o.id];
        ImVec4 color;
        bool   ok = true;
        if (parseColor(text, color)) {
            float side = mc::buttonHeight();
            auto  a = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton("##swatch", {side, side})) ImGui::OpenPopup("##picker");
            auto* dl = ImGui::GetWindowDrawList();
            ImVec2 b{a.x + side, a.y + side};
            dl->AddRectFilled(a, b, ImGui::IsItemHovered() ? mc::White : mc::Gray);
            ImGui::RenderColorRectWithAlphaCheckerboard(dl, {a.x + px(), a.y + px()}, {b.x - px(), b.y - px()}, ImGui::ColorConvertFloat4ToU32(color), s(8), {0, 0});
            mc::tooltip(i18n::tr("色を選ぶ"));
            if (ImGui::BeginPopup("##picker")) {
                bool alpha = text.size() == 9;
                ImGui::SetNextItemWidth(s(260));
                if (ImGui::ColorPicker4("##color", &color.x, (alpha ? ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreviewHalf : ImGuiColorEditFlags_NoAlpha) | ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoInputs)) {
                    text = writeColor(color, alpha);
                    ok   = api::setString(o, text);
                }
                ImGui::EndPopup();
            }
            ImGui::SameLine(0, s(4));
            width -= side + s(4);
        }
        ImGui::SetNextItemWidth(width);
        pushInputStyle();
        std::vector<char> buffer(o.maxBytes + 1, 0);
        std::memcpy(buffer.data(), text.data(), std::min<std::size_t>(text.size(), o.maxBytes));
        bool edited = ImGui::InputText("##s", buffer.data(), o.maxBytes);
        bool active = ImGui::IsItemActive();
        // The LeviLamina C API: when it is complete, not at every letter.
        bool commit = o.hub.empty() ? edited : ImGui::IsItemDeactivatedAfterEdit();
        popInputStyle();
        if (edited) text = buffer.data();
        if (commit) ok = api::setString(o, text);
        else if (!edited && !active && !ImGui::IsPopupOpen("##picker")) ok = api::getString(o, text);
        graphics::noteText(text);
        return ok;
    }
    default: return true;
    }
}

// A button in the two columns, or a line with its name on the left, as Java's key settings. The description is the tooltip.
bool apiRow(Mod const& mod, api::Option const& o, Grid& grid) {
    bool  button = isButton(o);
    float width  = grid.next(!button || !Grid::fits(longest(o)));
    ImGui::PushID(o.id.c_str());
    bool ok = true;
    if (button) {
        ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + width, a.y + mc::buttonHeight()};
        ok = apiControl(mod, o, width);
        if (o.kind != api::Option::Kind::Enum && ImGui::IsMouseHoveringRect(a, b)) mc::tooltip(o.tooltip);
    } else {
        float  ctrlW = px() * (o.isKey ? 118 : 130), textW = width - ctrlW - px() * 6;
        ImVec2 a     = ImGui::GetCursorScreenPos();
        auto   label = mc::fit(mc::body(), o.label, textW);
        mc::say(ImGui::GetWindowDrawList(), {a.x, a.y + std::round((mc::buttonHeight() - mc::body()->FontSize) * .5f + px() * .5f)}, mc::White, label);
        ImGui::Dummy({textW, mc::buttonHeight()});
        mc::tooltip((label == o.label ? "" : o.label + "\n") + (o.isKey ? std::string() : o.tooltip));
        ImGui::SetCursorScreenPos({a.x + width - ctrlW, a.y});
        ok = apiControl(mod, o, ctrlW);
    }
    ImGui::PopID();
    return ok;
}

std::string tabTitle(api::Category const& c) { return c.id == "general" && c.title.empty() ? i18n::tr("一般") : c.title; }

// A tab like those of Java's world creation screen: open at the bottom and underlined when it is the current one.
bool javaTab(char const* id, std::string const& title, ImVec2 a, ImVec2 b, bool current, bool dimmed) {
    ImGui::SetCursorScreenPos(a);
    auto   h  = mc::hit(id, {b.x - a.x, b.y - a.y}, true);
    auto*  dl = ImGui::GetWindowDrawList();
    float  o  = px();
    if (!current) a.y += o * 2;
    ImU32 edge = current || h.hovered ? mc::White : mc::rgb(0x707070);
    dl->AddRectFilled(a, b, current ? mc::Well : mc::rgb(0x000000, 170));
    dl->AddRectFilled({a.x + o, a.y}, {b.x - o, a.y + o}, edge);
    dl->AddRectFilled({a.x, a.y + o}, {a.x + o, b.y}, edge);
    dl->AddRectFilled({b.x - o, a.y + o}, {b.x, b.y}, edge);
    auto   text = mc::fit(mc::body(), title, b.x - a.x - o * 6);
    float  w = mc::measure(text).x, x = std::round((a.x + b.x - w) * .5f), y = std::round((a.y + b.y - mc::body()->FontSize) * .5f + o * .5f);
    mc::say(dl, {x, y}, dimmed ? mc::Dim : mc::White, text);
    if (current) dl->AddRectFilled({x, b.y - o * 3}, {x + w, b.y - o * 2}, mc::White);
    return h.pressed;
}

// Settings registered by the mod itself through ModMenuApi, or shared through the LeviLamina C API. Values are read
// and written through its callbacks as they change. Tabs and a search above, the options in a list below.
void apiPage(ImVec2 a, ImVec2 b) {
    auto* mod    = selection();
    auto  screen = mod ? apiScreen(*mod) : std::nullopt;
    bool  usable = screen && !screen->failed;
    std::string query = lower(apiQuery.data());
    auto matches = [&](api::Category const& c, api::Option const& o) {
        if (o.kind == api::Option::Kind::Header) return false;
        return query.empty() || lower(tabTitle(c) + "\n" + o.group + "\n" + o.label + "\n" + o.tooltip + "\n" + o.description + "\n" + o.value + "\n" + o.id).find(query) != std::string::npos;
    };
    std::size_t total = 0;
    if (usable)
        for (auto const& c : screen->categories) total += c.options.size();
    float top = a.y;
    if (usable && (screen->categories.size() > 1 || total > 12)) {
        apiCategory = std::clamp(apiCategory, 0, int(screen->categories.size()) - 1);
        float h = px() * 24, o = px(), screenW = ImGui::GetIO().DisplaySize.x;
        static std::string findFor;   // Ctrl+F brings the search where it is not shown by itself
        bool wants = ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F, false);
        if (wants) findFor = selected;
        bool find = total > 40 || findFor == selected || !query.empty();
        std::vector<std::string> titles;
        std::vector<std::ptrdiff_t> counts;
        float wanted = 0;
        for (auto const& c : screen->categories) {
            counts.push_back(std::count_if(c.options.begin(), c.options.end(), [&](auto const& option) { return matches(c, option); }));
            titles.push_back(tabTitle(c) + (query.empty() ? "" : " (" + std::to_string(counts.back()) + ")"));
            wanted += std::max(mc::measure(titles.back()).x + o * 16, o * 56) + o;
        }
        if (titles.size() > 1) {
            float room = b.x - a.x, squeeze = std::min(1.f, room / wanted), x = std::round((screenW - wanted * squeeze) * .5f);
            for (std::size_t i = 0; i < titles.size(); ++i) {
                float w = std::floor(std::max(mc::measure(titles[i]).x + o * 16, o * 56) * squeeze / o) * o;
                if (javaTab(("tab" + std::to_string(i)).c_str(), titles[i], {x, a.y}, {x + w, a.y + h}, query.empty() && apiCategory == int(i), !query.empty() && !counts[i])) {
                    apiCategory = int(i);
                    apiQuery[0] = 0;
                    notice.clear();
                }
                x += w + o;
            }
            top += h + o * 2;
        }
        if (find) {
            float w = o * 200;
            ImGui::SetCursorScreenPos({std::round((screenW - w) * .5f), top + o * 3});
            if (wants) ImGui::SetKeyboardFocusHere();
            mc::field("##find", apiQuery.data(), apiQuery.size(), i18n::tr("設定を検索..."), w, ImGuiInputTextFlags_EscapeClearsAll);
            top += mc::buttonHeight() + o * 8;
        }
    }
    // The list goes across the whole screen, its rows stay in the middle.
    float full = ImGui::GetIO().DisplaySize.x;
    auto* dl   = ImGui::GetWindowDrawList();
    dl->AddRectFilled({0, top}, {full, b.y}, mc::rgb(0x000000, 60));
    mc::well(dl, {0, top}, {full, b.y});
    ImGui::SetCursorScreenPos({0, top});
    static std::string shownTab;   // another tab, mod or search starts at the top
    if (auto tab = selected + "/" + (query.empty() ? std::to_string(apiCategory) : "?" + query) + (apiKeysOnly ? "k" : ""); tab != shownTab) {
        shownTab = tab;
        ImGui::SetNextWindowScroll({0, 0});
    }
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {s(6), 0});
    ImGui::BeginChild("api-options", {std::min(full, b.x + px() * 6), b.y - top});
    float width = std::min(b.x - a.x, px() * 480);
    auto middle = [&](std::string const& text, ImU32 ink) {
        auto line = mc::fit(mc::body(), text, width);
        ImGui::SetCursorPosX(std::round((full - mc::measure(line).x) * .5f));
        mc::text(line, ink);
    };
    auto heading = [&](std::string const& text, ImU32 ink) {
        ImGui::Dummy({0, px() * 8});
        middle(text, ink);
        ImGui::Dummy({0, px() * 3});
    };
    ImGui::Dummy({0, px() * 6});
    if (!usable) {
        ImGui::Dummy({0, px() * 8});
        if (screen) middle(i18n::tr("このMODの設定画面でエラーが起きたため、表示を止めました。"), mc::Off);
        else middle(i18n::tr("このMODの設定画面は利用できません。"), mc::Gray);
    } else {
        ImU32 const yellow = mc::rgb(0xFFFF55);
        bool ok = true, any = false;
        Grid grid;
        auto title = [&](std::string const& text, ImU32 ink) { grid.end(); heading(text, ink); grid.y = ImGui::GetCursorPosY(); };
        for (std::size_t i = 0; i < screen->categories.size() && ok; ++i) {
            auto const& c = screen->categories[i];
            if (query.empty() && int(i) != apiCategory) continue;
            std::string group;
            bool titled = query.empty();
            for (auto const& o : c.options) {
                if (o.kind == api::Option::Kind::Header) {
                    if (query.empty()) { title(o.label, yellow); group.clear(); }
                    continue;
                }
                if (!matches(c, o)) continue;
                any = true;
                if (!titled) { title(tabTitle(c), yellow); titled = true; }
                if (query.empty() && o.group != group) {
                    group = o.group;
                    if (!group.empty()) title(group, mc::White); else grid.end();
                }
                if (!(ok = apiRow(*mod, o, grid))) break;
            }
        }
        grid.end();
        if (!any) { ImGui::Dummy({0, px() * 8}); middle(i18n::tr("一致する設定がありません。"), mc::Gray); }
        if (!ok) {
            api::markFailed(mod->manifestName);
            notice = i18n::tr("このMODの設定画面でエラーが起きたため、表示を止めました。");
        }
        ImGui::Dummy({0, px() * 6});
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

void preferencesPage(ImVec2 a, ImVec2 b) {
    mc::well(ImGui::GetWindowDrawList(), {a.x - s(16), a.y}, {b.x + s(16), b.y});
    ImGui::SetCursorScreenPos({a.x, a.y + s(6)});
    ImGui::BeginChild("preferences", {b.x - a.x, b.y - a.y - s(10)});
    bool   changed = false;
    float  full    = ImGui::GetContentRegionAvail().x;
    auto   middle  = [&](std::string const& text, ImU32 ink) {
        auto line = mc::fit(mc::body(), text, full);
        ImGui::SetCursorPosX(std::round((full - mc::measure(line).x) * .5f));
        mc::text(line, ink);
    };
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {s(6), 0});
    Grid grid;
    auto title = [&](char const* text) { grid.end(); ImGui::Dummy({0, px() * 5}); middle(text, mc::White); ImGui::Dummy({0, px() * 4}); grid.y = ImGui::GetCursorPosY(); };
    // "Name: value"; both columns when the name is long
    auto choice = [&](char const* id, std::string const& label, std::string const& value, char const* about) {
        float w       = grid.next(!Grid::fits(label + ": " + value));
        bool  pressed = mc::cycle(id, label, value, mc::White, {w, 0});
        mc::tooltip(about);
        return pressed;
    };
    auto flag = [&](char const* id, char const* label, char const* about, bool& value) {
        if (choice(id, label, value ? i18n::tr("オン") : i18n::tr("オフ"), about)) value = !value, changed = true;
    };
    ImGui::Dummy({0, px() * 3});
    grid.y = ImGui::GetCursorPosY();
    auto const& code = preferences.language;
    if (choice("language", i18n::tr("言語"), code == "ja_JP" ? "日本語" : code == "en_US" ? "English" : code == "zh_CN" ? "简体中文" : i18n::tr("ゲームに合わせる"), i18n::tr("表示言語を変更します。ゲーム追従が利用できない場合はWindowsの言語を使います。"))) {
        preferences.language = code == "auto" ? "ja_JP" : code == "ja_JP" ? "en_US" : code == "en_US" ? "zh_CN" : "auto";
        i18n::select(preferences.language);
        changed = true;
    }
    if (pendingScale < 0) pendingScale = float(preferences.scale);
    double scale = pendingScale;
    ImGui::SetNextItemWidth(grid.next(false));
    if (slider("##scale", scale, .75, 1.75, "%.2f", i18n::tr("表示サイズ"))) pendingScale = float(scale);
    if (ImGui::IsItemDeactivatedAfterEdit()) preferences.scale = pendingScale, changed = true;
    mc::tooltip(i18n::tr("ドラッグを離したときに反映します。"));
    title(i18n::tr("一覧"));
    flag("libs", i18n::tr("ライブラリを表示"), i18n::tr("他のMODが使う前提MODも一覧に出します。"), preferences.libraries);
    flag("disabled", i18n::tr("無効なMODを表示"), i18n::tr("無効にしたMODも一覧に残します。"), preferences.disabled);
    flag("unloaded", i18n::tr("未ロードのMODを表示"), i18n::tr("読み込まれていないMODも一覧に出します。"), preferences.unloaded);
    flag("badges", i18n::tr("ラベルを表示"), i18n::tr("名前の横に更新・無効・LeviLamina などを表示します。"), preferences.badges);
    flag("search", i18n::tr("説明文も検索"), i18n::tr("MOD名に加えて説明文からも探します。"), preferences.searchDescriptions);
    flag("remember", i18n::tr("選んだMODを記憶"), i18n::tr("次に開いたとき前回のMODを選んだ状態にします。"), preferences.remember);
    flag("extras", i18n::tr("詳細にキーやコマンドも出す"), i18n::tr("MODのキー、コマンド、種類、フォルダーなど、Java版のMod Menuにない項目も詳細に出します。"), preferences.extras);
    title(i18n::tr("メニューの接続"));
    if (choice("fallback", i18n::tr("ボタン未追加時の代替キー"), preferences.fallbackKey ? "F" + std::to_string(preferences.fallbackKey - VK_F1 + 1) : i18n::tr("オフ"), i18n::tr("初期状態はオフ。ボタンの追加を確認できない場合だけ有効です。")))
        preferences.fallbackKey = preferences.fallbackKey == 0 ? VK_F6 : preferences.fallbackKey == VK_F10 ? 0 : preferences.fallbackKey + 1, changed = true;
    grid.end();
    middle(native::menuStatus(), mc::Gray);
    ImGui::PopStyleVar();
    if (changed) persist();
    ImGui::EndChild();
}

// ------------------------------------------------------------------ mod list (left)
void openFiles(Mod const& mod) {
    if (mod.configs.empty()) {
        notice = i18n::tr("このMODには編集できる設定ファイルがありません。");
        return;
    }
    documents = openConfigs(mod);
    documentIndex = 0;
    page = Page::Config;
    notice.clear();
}
// What the configure button does, most specific first: the mod's own menu
// (API), a screen it registered (API), its menu hotkey ("open"),
// what it shares through the LeviLamina C API, then its JSON files.
enum class ConfigAction { None, External, Screen, Hotkey, Files };
ConfigAction configAction(Mod const& mod) {
    if (api::hasExternal(mod.manifestName)) return ConfigAction::External;
    if (api::screen(mod.manifestName)) return ConfigAction::Screen;
    if (mod.configDisabled) return ConfigAction::None;
    if (mod.open.is_object() && mod.open.contains("hotkey")) return ConfigAction::Hotkey;
    if (hub::screen(mod.manifestName)) return ConfigAction::Screen;
    return mod.configs.empty() ? ConfigAction::None : ConfigAction::Files;
}
// The mod's menu hotkey. Bindings can change, so they are read from the
// mod's own config each time when "open.hotkey" says where they live.
bool openChord(Mod const& mod, keys::Chord& chord, std::string& error) {
    auto const& hotkey = mod.open.is_object() && mod.open.contains("hotkey") ? mod.open["hotkey"] : Json();
    std::string text;
    if (hotkey.is_string()) text = hotkey.get<std::string>();
    else if (hotkey.is_object()) {
        text = hotkey.value("default", std::string{});
        auto file = hotkey.value("file", std::string{}), key = hotkey.value("key", std::string{});
        if (!file.empty() && !key.empty()) {
            auto path = mod.folder / wide(file);
            auto config = contained(mod.folder, path) ? Json::parse(readFile(path), nullptr, false, true) : Json();
            if (auto* value = config.is_discarded() ? nullptr : findKey(config, dottedKey(key))) {
                if (value->is_null()) { error = i18n::tr("MODのメニューを開くキーが設定されていません。"); return false; }
                if (value->is_string()) text = value->get<std::string>();
                else if (value->is_number_integer()) text = "VK_" + std::to_string(value->get<std::int64_t>());
            }
        }
    }
    if (text.empty() || !keys::parse(text, chord)) {
        error = text.empty() ? i18n::tr("MODのメニューを開くキーが設定されていません。") : i18n::tr("MODのメニューを開くキーを読み取れません: ") + text;
        return false;
    }
    return true;
}
std::string openLabel(Mod const& mod) {
    if (mod.open.is_object() && mod.open.contains("label"))
        if (auto t = translated(mod.open["label"]); !t.empty()) return t;
    return i18n::tr("MODのメニューを開く");
}
std::vector<std::function<void()>> afterClose;
// The page made of what the selected mod registered or shares; keysOnly: just its keys.
void showOptions(bool keysOnly) {
    page = Page::Api;
    apiKeysOnly = keysOnly;
    apiCategory = 0;
    apiQuery[0] = 0;
    apiText.clear();
    notice.clear();
}
void configure(Mod const& mod) {
    switch (configAction(mod)) {
    case ConfigAction::External: {
        auto name = mod.manifestName;
        afterClose.push_back([name] {
            if (!api::openExternal(name)) log::warn("Could not open the menu of {}", name);
        });
        close();
        break;
    }
    case ConfigAction::Screen:
        showOptions(false);
        break;
    case ConfigAction::Hotkey: {
        keys::Chord chord;
        std::string error;
        if (!openChord(mod, chord, error)) { notice = error; break; }
        auto delay = mod.open.value("delayMs", 150);
        keys::pressLater(chord, unsigned(std::clamp(delay, 0, 2000)) + 60);
        close();
        break;
    }
    case ConfigAction::Files: openFiles(mod); break;
    case ConfigAction::None: notice = i18n::tr("このMODには編集できる設定ファイルがありません。"); break;
    }
}
void runCommand(Command const& c) {
    keys::typeCommandLater(c.command, !c.detected, 250);
    close();
}
void openConfiguration(Mod const& mod) { configure(mod); }
void modRow(Mod const& mod, float width) {
    auto*  dl     = ImGui::GetWindowDrawList();
    // Rows are one GUI scale smaller than the rest, letters and all, where that can still be read.
    struct Smaller {
        float before = unit;
        Smaller(bool wanted) {
            auto* small = static_cast<ImFont*>(graphics::smallFont());
            if (wanted && small) { mc::inUse = small; unit -= 1; }
        }
        ~Smaller() { mc::inUse = nullptr; unit = before; }
    } smaller(unit >= 3);
    float  iconS  = px() * 32;
    float  lineH  = mc::body()->FontSize;
    float  height = iconS + px() * 4;
    float  indent = mod.parent.empty() ? 0 : s(18);
    ImVec2 p      = ImGui::GetCursorScreenPos();
    ImGui::PushID(mod.id.c_str());
    if (ImGui::InvisibleButton("##row", {width, height})) {
        selected = mod.id;
        persist();
    }
    bool hovered = ImGui::IsItemHovered();
    if(keyboardSelection==mod.id){ImGui::SetScrollHereY(.5f);keyboardSelection.clear();}
    if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        selected = mod.id;
        persist();
        openConfiguration(mod);
    }
#ifdef BE_PREVIEW
    previewRows[mod.id] = {p.x + width * .5f, p.y + height * .5f};
#endif
    ImGui::PopID();
    bool   active = selected == mod.id;
    ImVec2 a{p.x + indent, p.y}, b{p.x + width, p.y + height};
    if (active) {
        dl->AddRectFilled(a, b, mc::Black);
        dl->AddRect(a, b, mc::rgb(0x808080), 0, 0, px());
    } else if (hovered) dl->AddRectFilled(a, b, mc::rgb(0xFFFFFF, 22));
    if (indent > 0) dl->AddRectFilled({p.x + s(7), p.y}, {p.x + s(7) + px(), p.y + height * .5f}, mc::rgb(0x808080));

    ImVec2 ip{a.x + px() * 2, a.y + px() * 2};
    drawIcon(dl, mod, ip, iconS);
    float tx = ip.x + iconS + px() * 3, right = b.x - px() * 3;
    dl->PushClipRect(a, {right, b.y}, true);
    // The name with its badges, then the description.
    float y    = ip.y + px();
    auto  name = mc::fit(mc::body(), mod.name, (right - tx) * .7f);
    mc::say(dl, {tx, y}, mod.enabled ? mc::White : mc::Gray, name);
    if (preferences.badges) drawTags(dl, tagsFor(mod), {tx + mc::measure(name).x + px() * 2, y - px() * 2}, right);
    y += lineH + px() * 2;
    auto desc = descriptionFor(mod);
    std::replace(desc.begin(), desc.end(), '\n', ' ');
    tx += px() * 3;
    {
        auto const* end   = desc.c_str() + desc.size();
        auto const* first = mc::body()->CalcWordWrapPositionA(1.f, desc.c_str(), end, right - tx);
        mc::say(dl, {tx, y}, mc::Dim, std::string(desc.c_str(), first));
        while (*first == ' ') ++first;
        mc::say(dl, {tx, y + lineH + px()}, mc::Dim, mc::fit(mc::body(), std::string(first, end), right - tx));
    }
    dl->PopClipRect();
}

void modList(ImVec2 a, ImVec2 b) {
    auto* dl    = ImGui::GetWindowDrawList();
    float width = b.x - a.x, side = mc::buttonHeight();
    ImGui::SetCursorScreenPos(a);
    if(focusSearch){ImGui::SetKeyboardFocusHere();focusSearch=false;}
    mc::field("##query", query.data(), query.size(), i18n::tr("MODを検索..."), width - side - s(6));
    ImGui::SameLine(0, s(6));
    if (mc::glyphButton("filters", side, mc::funnel, showFilters)) showFilters = !showFilters;
    mc::tooltip(i18n::tr("並び替え・絞り込み"));
    float y = a.y + side + s(8);
    if (showFilters) {
        // Cycling buttons, two per row.
        float half = (width - s(6)) * .5f;
        auto  at   = [&](int i) { ImGui::SetCursorScreenPos({a.x + (i % 2) * (half + s(6)), y + (i / 2) * (side + s(6))}); };
        bool  changed = false;
        at(0);
        if (mc::cycle("sort", i18n::tr("並び順"), preferences.updateFirst ? i18n::tr("更新あり優先") : preferences.reverse ? i18n::tr("名前 Z-A") : i18n::tr("名前 A-Z"), mc::White, {half, side})) {
            if(preferences.updateFirst){preferences.updateFirst=false;preferences.reverse=false;}
            else if(preferences.reverse){preferences.updateFirst=true;preferences.reverse=false;}
            else preferences.reverse=true;
            changed=true;
        }
        at(1);
        if (mc::cycle("libs", i18n::tr("ライブラリ"), preferences.libraries ? i18n::tr("表示") : i18n::tr("非表示"), preferences.libraries ? mc::On : mc::Off, {half, side})) preferences.libraries = !preferences.libraries, changed = true;
        at(2);
        if (mc::cycle("dis", i18n::tr("無効なMOD"), preferences.disabled ? i18n::tr("表示") : i18n::tr("非表示"), preferences.disabled ? mc::On : mc::Off, {half, side})) preferences.disabled = !preferences.disabled, changed = true;
        at(3);
        if (mc::cycle("unl", i18n::tr("未ロード"), preferences.unloaded ? i18n::tr("表示") : i18n::tr("非表示"), preferences.unloaded ? mc::On : mc::Off, {half, side})) preferences.unloaded = !preferences.unloaded, changed = true;
        at(4);
        if (mc::cycle("badges", i18n::tr("ラベル"), preferences.badges ? i18n::tr("表示") : i18n::tr("非表示"), preferences.badges ? mc::On : mc::Off, {half, side})) preferences.badges = !preferences.badges, changed = true;
        if (changed) persist();
        y += (side + s(6)) * 3 + s(2);
    }
    auto visible = visibleMods();
    mc::say(dl, {a.x, y}, mc::White, std::to_string(visible.size()) + i18n::tr(" 個のMODを表示中") + (visible.size() != catalog.size() ? i18n::tr("（全 ") + std::to_string(catalog.size()) + i18n::tr(" 個）") : ""));
    y += mc::body()->FontSize + s(10);

    float wellPad = s(6);
    mc::well(dl, {a.x - wellPad, y}, {b.x + wellPad, b.y});
    ImGui::SetCursorScreenPos({a.x - wellPad + s(2), y + s(4)});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, s(2)});
    ImGui::BeginChild("catalog", {width + wellPad * 2 - s(4), b.y - y - s(8)});
    float rowW = ImGui::GetContentRegionAvail().x - s(2);
    if (visible.empty()) {
        ImGui::Dummy({0, s(10)});
        ImGui::SetCursorPosX(s(10));
        mc::text(query[0] ? i18n::tr("検索に一致するMODはありません。") : i18n::tr("表示できるMODはありません。"), mc::Gray);
    }
    for (auto index : visible) modRow(catalog[index], rowW);
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

// ------------------------------------------------------------------ details (right)
void label(std::string const& title) {
    ImGui::Dummy({0, s(8)});
    mc::text(title, mc::White);
}

// ------------------------------------------------------------------ README (Markdown)
// A small renderer for the Markdown found in mod READMEs: headings, lists,
// quotes, code, tables and rules; bold, inline code and clickable links.
// Images and HTML layout tags are left out.
namespace md {
enum Style : unsigned { Plain = 0, Bold = 1, Code = 2, Link = 4 };
struct Run { std::string text; unsigned style{}; std::string url; };

std::string stripTags(std::string const& line) {
    std::string out;
    for (std::size_t i = 0; i < line.size();) {
        if (line[i] == '<') {
            auto close = line.find('>', i);
            if (close == std::string::npos) { out += line.substr(i); break; }
            auto tag = lower(line.substr(i + 1, close - i - 1));
            if (tag.starts_with("br")) out += '\n';
            else if (tag.starts_with("http://") || tag.starts_with("https://")) out += line.substr(i, close - i + 1);  // autolink, kept
            i = close + 1;
            continue;
        }
        if (line[i] == '&') {
            static constexpr std::pair<std::string_view, char> entities[]{{"&nbsp;", ' '}, {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&#39;", '\''}};
            auto found = std::find_if(std::begin(entities), std::end(entities), [&](auto const& e) { return line.compare(i, e.first.size(), e.first) == 0; });
            if (found != std::end(entities)) {
                out += found->second;
                i += found->first.size();
                continue;
            }
        }
        out += line[i++];
    }
    return out;
}
// "[text](url)" starting at open: mid is the "]" before "(", end the closing ")".
// Brackets nest, so a badge "[![alt](image)](link)" is one link.
bool bracketed(std::string const& line, std::size_t open, std::size_t& mid, std::size_t& end) {
    int depth = 0;
    for (mid = open; mid < line.size(); ++mid) {
        if (line[mid] == '\\') { ++mid; continue; }
        if (line[mid] == '[') ++depth;
        else if (line[mid] == ']' && --depth == 0) break;
    }
    if (mid + 1 >= line.size() || line[mid + 1] != '(') return false;
    depth = 0;
    for (end = mid + 1; end < line.size(); ++end) {
        if (line[end] == '(') ++depth;
        else if (line[end] == ')' && --depth == 0) return true;
    }
    return false;
}
std::vector<Run> runs(std::string const& source, unsigned base = Plain) {
    std::vector<Run> out;
    std::string text;
    unsigned style = base;
    auto flush = [&] {
        if (!text.empty()) out.push_back({text, style, {}});
        text.clear();
    };
    std::string line = stripTags(source);
    for (std::size_t i = 0; i < line.size();) {
        char c = line[i];
        if (c == '\\' && i + 1 < line.size() && std::ispunct((unsigned char)line[i + 1])) { text += line[i + 1]; i += 2; continue; }
        if (c == '`') {
            auto close = line.find('`', i + 1);
            if (close != std::string::npos) {
                flush();
                out.push_back({line.substr(i + 1, close - i - 1), style | Code, {}});
                i = close + 1;
                continue;
            }
        }
        if ((c == '*' || c == '_') && i + 1 < line.size() && line[i + 1] == c) {
            flush();
            style ^= Bold;
            i += 2;
            continue;
        }
        if (c == '~' && i + 1 < line.size() && line[i + 1] == '~') { i += 2; continue; }
        // *emphasis*: the markers go, the words stay.
        if (c == '*' && i + 1 < line.size() && line[i + 1] != ' ' && line.find('*', i + 1) != std::string::npos) { ++i; continue; }
        if (c == '!' && i + 1 < line.size() && line[i + 1] == '[') {
            std::size_t mid, end;
            if (bracketed(line, i + 1, mid, end)) { i = end + 1; continue; }  // image
        }
        if (c == '[') {
            std::size_t mid, end;
            if (bracketed(line, i, mid, end)) {
                flush();
                auto url = line.substr(mid + 2, end - mid - 2);
                if (auto space = url.find(' '); space != std::string::npos) url.resize(space);  // [x](url "title")
                for (auto& r : runs(line.substr(i + 1, mid - i - 1), style)) {
                    if (url.starts_with("http://") || url.starts_with("https://")) { r.style |= Link; r.url = url; }
                    out.push_back(r);
                }
                i = end + 1;
                continue;
            }
        }
        if (c == '<' || line.compare(i, 8, "https://") == 0 || line.compare(i, 7, "http://") == 0) {
            bool angle = c == '<';
            auto begin = i + (angle ? 1 : 0);
            auto end = angle ? line.find('>', begin) : line.find_first_of(" \t)>]", begin);
            if (end == std::string::npos) end = line.size();
            auto url = line.substr(begin, end - begin);
            while (!angle && !url.empty() && std::strchr(".,;:", url.back())) { url.pop_back(); --end; }
            if (url.starts_with("http")) {
                flush();
                out.push_back({url, style | Link, url});
                i = end + (angle ? 1 : 0);
                continue;
            }
        }
        text += c;
        ++i;
    }
    flush();
    return out;
}
// Splits text into wrap units: words with their trailing space, and single
// CJK characters (which may break anywhere).
std::vector<std::string> pieces(std::string const& text) {
    std::vector<std::string> out;
    std::string word;
    for (std::size_t i = 0; i < text.size();) {
        unsigned char c = text[i];
        int n = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
        n = int(std::min<std::size_t>(n, text.size() - i));
        auto ch = text.substr(i, n);
        i += n;
        if (ch == "\n") { if (!word.empty()) out.push_back(word); word.clear(); out.push_back("\n"); continue; }
        if (n >= 3) {   // CJK and other wide scripts
            if (!word.empty()) out.push_back(word);
            word.clear();
            out.push_back(ch);
            continue;
        }
        word += ch;
        if (ch == " ") { out.push_back(word); word.clear(); }
    }
    if (!word.empty()) out.push_back(word);
    return out;
}
// Lays out runs from the cursor, wrapping at width. Returns nothing; advances the cursor.
void flow(std::vector<Run> const& runs, float width, ImU32 ink, ImFont* font = nullptr) {
    font = font ? font : mc::body();
    auto* dl = ImGui::GetWindowDrawList();
    ImVec2 origin = ImGui::GetCursorScreenPos();
    float lineH = font->FontSize + px(), x = 0, y = 0;
    bool windowHovered = ImGui::IsWindowHovered();
    auto place = [&](std::string const& piece, Run const& run) {
        if (piece == "\n") { x = 0; y += lineH; return; }
        ImFont* f = run.style & Bold ? mc::strong() : font;
        float w = f->CalcTextSizeA(font->FontSize, FLT_MAX, 0, piece.c_str()).x;
        if (x > 0 && x + w > width && piece != " ") { x = 0; y += lineH; }
        if (x == 0 && piece == " ") return;
        ImVec2 p{origin.x + x, origin.y + y};
        ImU32 color = run.style & Link ? mc::Link : run.style & Code ? mc::rgb(0xB8D8B8) : ink;
        if (run.style & Code) dl->AddRectFilled({p.x - 1, p.y}, {p.x + w + 1, p.y + font->FontSize + 1}, mc::rgb(0x000000, 90));
        if (run.style & Link) {
            ImVec2 q{p.x + w, p.y + font->FontSize};
            bool hovered = windowHovered && ImGui::IsMouseHoveringRect(p, q);
            if (hovered) {
                color = mc::rgb(0x9DBBFF);
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("%s", run.url.c_str());
                if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) openUrl(run.url);
            }
            dl->AddRectFilled({p.x, q.y}, {q.x, q.y + px()}, color);
        }
        mc::say(dl, f, font->FontSize, p, color, piece.c_str());
        x += w;
    };
    for (auto const& run : runs)
        for (auto const& piece : pieces(run.text)) {
            ImFont* f = run.style & Bold ? mc::strong() : font;
            float w = f->CalcTextSizeA(font->FontSize, FLT_MAX, 0, piece.c_str()).x;
            if (w <= width || piece.size() <= 1) { place(piece, run); continue; }
            // A word longer than the line (a URL): break it by character.
            for (std::size_t i = 0; i < piece.size();) {
                unsigned char c = piece[i];
                int n = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
                place(piece.substr(i, n), run);
                i += n;
            }
        }
    ImGui::Dummy({width, y + lineH});
}
bool listItem(std::string const& line, std::size_t& indent, std::string& marker, std::string& rest) {
    indent = line.find_first_not_of(' ');
    if (indent == std::string::npos) return false;
    auto t = line.substr(indent);
    if (t.size() >= 2 && (t[0] == '-' || t[0] == '*' || t[0] == '+') && t[1] == ' ') {
        marker = "\xE2\x80\xA2";  // bullet
        rest = t.substr(2);
        if (rest.starts_with("[ ] ")) { marker = "\xE2\x98\x90"; rest.erase(0, 4); }
        else if (rest.starts_with("[x] ") || rest.starts_with("[X] ")) { marker = "\xE2\x98\x91"; rest.erase(0, 4); }
        return true;
    }
    std::size_t digits = 0;
    while (digits < t.size() && std::isdigit((unsigned char)t[digits])) ++digits;
    if (digits && digits < 4 && digits + 1 < t.size() && (t[digits] == '.' || t[digits] == ')') && t[digits + 1] == ' ') {
        marker = t.substr(0, digits) + ".";
        rest = t.substr(digits + 2);
        return true;
    }
    return false;
}
std::vector<std::string> cells(std::string line) {
    auto first = line.find_first_not_of(' ');
    if (first != std::string::npos) line.erase(0, first);
    if (line.starts_with("|")) line.erase(0, 1);
    while (!line.empty() && (line.back() == ' ' || line.back() == '\r')) line.pop_back();
    if (line.ends_with("|")) line.pop_back();
    std::vector<std::string> out;
    std::string cell;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '\\' && i + 1 < line.size() && line[i + 1] == '|') { cell += '|'; ++i; continue; }
        if (line[i] == '|') { out.push_back(cell); cell.clear(); continue; }
        cell += line[i];
    }
    out.push_back(cell);
    for (auto& c : out) {
        auto a = c.find_first_not_of(' '), b = c.find_last_not_of(' ');
        c = a == std::string::npos ? std::string{} : c.substr(a, b - a + 1);
    }
    return out;
}
bool separatorRow(std::string const& line) {
    auto t = line;
    t.erase(std::remove(t.begin(), t.end(), ' '), t.end());
    return t.size() >= 3 && t.find('-') != std::string::npos && t.find_first_not_of("|:-") == std::string::npos;
}
void render(std::string const& source, float width) {
    std::vector<std::string> lines;
    {
        std::istringstream in(source);
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            for (std::size_t tab; (tab = line.find('\t')) != std::string::npos;) line.replace(tab, 1, "    ");
            lines.push_back(line);
        }
    }
    std::string paragraph;
    auto flushParagraph = [&] {
        auto text = paragraph;
        paragraph.clear();
        if (text.find_first_not_of(" \n") == std::string::npos) return;
        flow(runs(text), width, mc::rgb(0xE0E0E0));
        ImGui::Dummy({0, s(4)});
    };
    bool comment = false;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        auto line = lines[i];
        // HTML comments may span lines.
        if (comment) {
            auto end = line.find("-->");
            if (end == std::string::npos) continue;
            comment = false;
            line = line.substr(end + 3);
        }
        for (std::size_t open; (open = line.find("<!--")) != std::string::npos;) {
            auto end = line.find("-->", open);
            if (end == std::string::npos) { line.resize(open); comment = true; break; }
            line.erase(open, end - open + 3);
        }
        auto first = line.find_first_not_of(' ');
        std::string t = first == std::string::npos ? std::string{} : line.substr(first);
        if (t.starts_with("```") || t.starts_with("~~~")) {
            flushParagraph();
            auto fence = t.substr(0, 3);
            float y0 = ImGui::GetCursorScreenPos().y, x0 = ImGui::GetCursorScreenPos().x;
            auto* dl = ImGui::GetWindowDrawList();
            dl->ChannelsSplit(2);
            dl->ChannelsSetCurrent(1);
            ImGui::Dummy({0, s(4)});
            for (++i; i < lines.size() && !lines[i].starts_with(fence); ++i) {
                ImGui::Indent(s(10));
                auto code = lines[i];
                mc::text(code.empty() ? " " : code, mc::rgb(0xB8D8B8), nullptr, width - s(20));
                ImGui::Unindent(s(10));
            }
            ImGui::Dummy({0, s(4)});
            dl->ChannelsSetCurrent(0);
            dl->AddRectFilled({x0, y0}, {x0 + width, ImGui::GetCursorScreenPos().y - s(2)}, mc::rgb(0x000000, 110));
            dl->ChannelsMerge();
            ImGui::Dummy({0, s(4)});
            continue;
        }
        if (t.empty()) { flushParagraph(); continue; }
        if (t.starts_with("#")) {
            auto level = t.find_first_not_of('#');
            if (level != std::string::npos && level <= 6 && t[level] == ' ') {
                flushParagraph();
                auto title = t.substr(level + 1);
                while (!title.empty() && (title.back() == '#' || title.back() == ' ')) title.pop_back();
                ImGui::Dummy({0, s(level <= 2 ? 8 : 4)});
                flow(runs(title, Bold), width, level <= 1 ? mc::White : mc::Gold, level <= 1 ? mc::large() : mc::strong());
                if (level <= 2) {
                    auto p = ImGui::GetCursorScreenPos();
                    ImGui::GetWindowDrawList()->AddRectFilled({p.x, p.y - s(2)}, {p.x + width, p.y - s(2) + px()}, mc::rgb(0xFFFFFF, 40));
                }
                ImGui::Dummy({0, s(2)});
                continue;
            }
        }
        if (separatorRow(t) && t.find('|') == std::string::npos && (t.starts_with("---") || t.starts_with("***") || t.starts_with("___"))) {
            flushParagraph();
            auto p = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddRectFilled({p.x, p.y + s(4)}, {p.x + width, p.y + s(4) + px()}, mc::rgb(0xFFFFFF, 50));
            ImGui::Dummy({width, s(10)});
            continue;
        }
        if (t.starts_with("|") && i + 1 < lines.size() && separatorRow(lines[i + 1])) {
            flushParagraph();
            std::vector<std::vector<std::string>> rows{cells(t)};
            for (i += 2; i < lines.size() && lines[i].find('|') != std::string::npos && !lines[i].empty(); ++i) rows.push_back(cells(lines[i]));
            --i;
            std::size_t columns = 0;
            for (auto const& r : rows) columns = std::max(columns, r.size());
            float cw = (width - s(8) * float(columns - 1)) / float(std::max<std::size_t>(columns, 1));
            for (std::size_t r = 0; r < rows.size(); ++r) {
                float top = ImGui::GetCursorScreenPos().y, left = ImGui::GetCursorScreenPos().x, bottom = top;
                for (std::size_t c = 0; c < rows[r].size(); ++c) {
                    ImGui::SetCursorScreenPos({left + float(c) * (cw + s(8)), top});
                    ImGui::BeginGroup();
                    flow(runs(rows[r][c], r == 0 ? Bold : Plain), cw, r == 0 ? mc::White : mc::rgb(0xD8D8D8));
                    ImGui::EndGroup();
                    bottom = std::max(bottom, ImGui::GetItemRectMax().y);
                }
                ImGui::GetWindowDrawList()->AddRectFilled({left, bottom + s(2)}, {left + width, bottom + s(2) + px()}, mc::rgb(0xFFFFFF, r == 0 ? 60 : 25));
                ImGui::SetCursorScreenPos({left, bottom + s(5)});
            }
            ImGui::Dummy({0, s(6)});
            continue;
        }
        if (t.starts_with(">")) {
            flushParagraph();
            std::string quote;
            for (; i < lines.size(); ++i) {
                auto q = lines[i];
                auto f = q.find_first_not_of(' ');
                if (f == std::string::npos || q[f] != '>') break;
                q = q.substr(f);
                while (q.starts_with(">")) q.erase(0, q.size() > 1 && q[1] == ' ' ? 2 : 1);
                if (q.starts_with("[!")) continue;  // GitHub alert marker
                quote += (quote.empty() ? "" : q.empty() ? "\n" : " ") + q;
            }
            --i;
            if (quote.find_first_not_of(" \n") == std::string::npos) continue;
            auto p = ImGui::GetCursorScreenPos();
            ImGui::Indent(s(12));
            flow(runs(quote), width - s(12), mc::Gray);
            ImGui::Unindent(s(12));
            ImGui::GetWindowDrawList()->AddRectFilled({p.x, p.y}, {p.x + px() * 2, ImGui::GetCursorScreenPos().y - s(4)}, mc::rgb(0xFFFFFF, 70));
            ImGui::Dummy({0, s(4)});
            continue;
        }
        std::size_t indent{};
        std::string marker, rest;
        if (listItem(line, indent, marker, rest)) {
            flushParagraph();
            // Continuation lines (indented, not a new item) belong to this item.
            while (i + 1 < lines.size()) {
                auto const& next = lines[i + 1];
                std::size_t ni{};
                std::string nm, nr;
                auto nf = next.find_first_not_of(' ');
                if (nf == std::string::npos || nf <= indent || listItem(next, ni, nm, nr)) break;
                rest += " " + next.substr(nf);
                ++i;
            }
            float level = s(14) * float(std::min<std::size_t>(indent / 2, 6));
            float markerW = std::max(mc::measure(marker).x + s(6), s(16));
            auto p = ImGui::GetCursorScreenPos();
            mc::say(ImGui::GetWindowDrawList(), {p.x + level, p.y}, mc::Gray, marker);
            ImGui::SetCursorScreenPos({p.x + level + markerW, p.y});
            ImGui::BeginGroup();
            flow(runs(rest), width - level - markerW, mc::rgb(0xE0E0E0));
            ImGui::EndGroup();
            ImGui::SetCursorScreenPos({p.x, ImGui::GetItemRectMax().y + s(2)});
            ImGui::Dummy({0, 0});
            continue;
        }
        auto plain = stripTags(line);
        if (plain.find_first_not_of(" \n") == std::string::npos) {
            if (line.find("<br") != std::string::npos) flushParagraph();
            continue;  // HTML layout only (images, <p>, <div>)
        }
        bool hardBreak = line.ends_with("  ") || line.ends_with("\\");
        if (line.ends_with("\\")) line.pop_back();
        paragraph += (paragraph.empty() || paragraph.back() == '\n' ? "" : " ") + t;
        if (hardBreak) paragraph += "\n";
    }
    flushParagraph();
}
}

// Underlined link text that opens a URL.
void linkText(char const* id, std::string const& title, std::string const& url) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 z = mc::measure(title);
    ImGui::PushID(id);
    bool clicked = ImGui::InvisibleButton("##link", z);
    bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    auto* dl = ImGui::GetWindowDrawList();
    ImU32 c  = hovered ? mc::rgb(0x9DBBFF) : mc::Link;
    mc::say(dl, p, c, title);
    dl->AddRectFilled({p.x, p.y + z.y}, {p.x + z.x, p.y + z.y + px()}, c);
    mc::tooltip(url);
    if (clicked) openUrl(url);
}

void details(ImVec2 a, ImVec2 b) {
    auto* dl  = ImGui::GetWindowDrawList();
    auto* mod = selection();
    if (!mod) {
        mc::say(dl, {a.x, a.y + s(40)}, mc::Gray, i18n::tr("左の一覧からMODを選んでください。"));
        return;
    }
    // Header: icon, name with tags, version, author, configure button.
    float iconS = px() * 32, side = mc::buttonHeight();
    drawIcon(dl, *mod, a, iconS);
    float tx = a.x + iconS + s(10), right = b.x - side - s(10);
    // Name with its badges, version, author: three lines beside the icon.
    float line = mc::body()->FontSize + px() * 2, ly = a.y + px();
    auto  name = mc::fit(mc::strong(), mod->name, (right - tx) * .7f);
    mc::say(dl, {tx, ly}, mc::White, name, mc::strong());
    if (preferences.badges) drawTags(dl, tagsFor(*mod), {tx + mc::measure(name, mc::strong()).x + px() * 2, ly - px() * 2}, right);
    if (!mod->version.empty()) mc::say(dl, {tx, ly + line}, mc::Dim, mc::fit(mc::body(), "v" + mod->version, right - tx));
    mc::say(dl, {tx, ly + line * 2}, mc::Dim, mc::fit(mc::body(), i18n::tr("作者: ") + (mod->author.empty() ? std::string(i18n::tr("不明")) : mod->author), right - tx));

    ImGui::SetCursorScreenPos({b.x - side, a.y});
    auto action = configAction(*mod);
    if (action != ConfigAction::None) {
        if (mc::glyphButton("configure", side, mc::sliders)) configure(*mod);
        mc::tooltip(action == ConfigAction::External || action == ConfigAction::Hotkey ? openLabel(*mod) : i18n::tr("このMODの設定を開く"));
    }

    // Action buttons in one row of equal widths.
    float by = a.y + iconS + s(10);
    float gap = s(6), w = (b.x - a.x - gap * 2) / 3;
    Update status;
    bool   checking{};
    {
        std::lock_guard lock(updateMutex);
        if (auto it = updates.find(mod->id); it != updates.end()) status = it->second;
        checking = updating.contains(mod->id);
    }
    ImGui::SetCursorScreenPos({a.x, by});
    if (mod->self) mc::button("toggle", i18n::tr("このMODは常に有効"), {w, 0}, false);
    else if (mc::cycle("toggle", i18n::tr("状態"), mod->enabled ? i18n::tr("有効") : i18n::tr("無効"), mod->enabled ? mc::On : mc::Off, {w, 0})) askToggle = true;
    ImGui::SetCursorScreenPos({a.x + w + gap, by});
    if (mc::button("folder", i18n::tr("フォルダーを開く"), {w, 0})) openFolder(mod->folder);
    ImGui::SetCursorScreenPos({a.x + (w + gap) * 2, by});
    if (mc::button("update", checking ? i18n::tr("確認中...") : i18n::tr("更新を確認"), {w, 0}, !checking)) {
        auto copy = *mod;
        {
            std::lock_guard lock(updateMutex);
            updating.insert(mod->id);
        }
        std::thread([copy = std::move(copy), key = preferences.curseforgeKey] {
            auto            update = checkUpdate(copy, key);
            std::lock_guard lock(updateMutex);
            updates[copy.id] = std::move(update);
            updating.erase(copy.id);
        }).detach();
    }

    // Scrolling information well.
    float top = by + mc::buttonHeight() + s(8);
    mc::well(dl, {a.x, top}, {b.x, b.y});
    ImGui::SetCursorScreenPos({a.x + s(10), top + s(8)});
    ImGui::BeginChild("info", {b.x - a.x - s(14), b.y - top - s(12)});
    static std::string shown;
    if (shown != selected) {
        ImGui::SetScrollY(0);
        shown = selected;
    }
    float wrap = ImGui::GetContentRegionAvail().x - s(4);
    mc::text(descriptionFor(*mod), mod->description.empty() ? mc::Dim : mc::White, nullptr, wrap);

    if (!status.version.empty()) {
        label(i18n::tr("更新:"));
        ImGui::Indent(s(12));
        if (status.newer) {
            mc::text(i18n::tr("公開中の最新版: ") + status.version, mc::On);
            mc::text(i18n::tr("対応するゲームのバージョンは配布元で確認してください。"), mc::Dim, nullptr, wrap - s(12));
        } else mc::text(i18n::tr("最新の状態です（公開中: ") + status.version + i18n::tr("）"), mc::Gray, nullptr, wrap - s(12));
        if (!status.url.empty()) linkText("release", i18n::tr("配布ページを開く"), status.url);
        ImGui::Unindent(s(12));
    }
    // The page reads like that of the Java Mod Menu; what Java does not have there is an option.
    // The mod's own menu and its settings files, when both exist.
    bool sharedScreen = action == ConfigAction::Screen && !api::screen(mod->manifestName) && !mod->configs.empty();
    if (preferences.extras && (action == ConfigAction::Hotkey || action == ConfigAction::External || sharedScreen)) {
        label(i18n::tr("設定:"));
        ImGui::Indent(s(12));
        std::string key;
        keys::Chord chord;
        std::string error;
        if (action == ConfigAction::Hotkey && openChord(*mod, chord, error)) key = "  (" + chord.text + ")";
        if (mc::button("open-menu", sharedScreen ? std::string(i18n::tr("このMODの設定を開く")) : openLabel(*mod) + key)) configure(*mod);
        if (action != ConfigAction::Screen && hub::screen(mod->manifestName)) {   // the mod has a screen of its own: this is the other way
            ImGui::SameLine(0, s(6));
            if (mc::button("open-shared", i18n::tr("ModMenuで編集"))) showOptions(false);
        } else if (!mod->configs.empty() && !mod->configDisabled) {
            ImGui::SameLine(0, s(6));
            if (mc::button("open-files", i18n::tr("設定ファイルを編集"))) openFiles(*mod);
        }
        ImGui::Unindent(s(12));
    }
    // Keys shared through the LeviLamina C API, from every mod whatever its settings look like.
    if (auto shared = preferences.extras ? hub::keys(mod->manifestName) : std::nullopt) {
        label(i18n::tr("キー:"));
        ImGui::Indent(s(12));
        for (auto const& key : shared->options) {
            if (!key.isKey || key.value.empty()) continue;
            bool clash = !key.description.empty();
            mc::text(prettyKeys(key.value) + "  -  " + (key.group.empty() ? "" : key.group + ": ") + key.label, clash ? mc::Off : mc::White, nullptr, wrap - s(12));
            if (clash) mc::text(i18n::tr("重複: ") + key.description, mc::Gray, nullptr, wrap - s(12));
        }
        if (mc::button("shared-keys", i18n::tr("キーを変更"))) {
            showOptions(true);
        }
        ImGui::Unindent(s(12));
    }
    if (preferences.extras && !mod->commands.empty()) {
        label(i18n::tr("コマンド:"));
        ImGui::Indent(s(12));
        float x0 = ImGui::GetCursorScreenPos().x, x = x0, y = ImGui::GetCursorScreenPos().y, limit = x0 + wrap - s(12);
        int index = 0;
        for (auto const& c : mod->commands) {
            auto text = [](std::string const& stored) { auto j = Json::parse(stored, nullptr, false); return j.is_discarded() ? stored : translated(j); };
            std::string title = c.label.empty() ? "/" + c.command : text(c.label);
            float w = std::min(mc::buttonWidth(title), limit - x0);
            if (x > x0 && x + w > limit) { x = x0; y += mc::buttonHeight() + s(6); }
            ImGui::SetCursorScreenPos({x, y});
            ImGui::PushID(index++);
            if (mc::button("##command", title, {w, 0})) runCommand(c);
            std::string tip = "/" + c.command;
            if (!c.description.empty()) tip = text(c.description) + "\n" + tip;
            tip += "\n" + std::string(c.detected ? i18n::tr("チャット欄に入力します（送信は自分で行います）。ワールド内で使えます。") : i18n::tr("チャット欄に入力して送信します。ワールド内で使えます。"));
            mc::tooltip(tip);
            ImGui::PopID();
            x += w + s(6);
        }
        ImGui::SetCursorScreenPos({x0, y + mc::buttonHeight()});
        ImGui::Dummy({0, 0});
        ImGui::Unindent(s(12));
    }
    if (!status.error.empty()) {
        label(i18n::tr("更新:"));
        ImGui::Indent(s(12));
        mc::text(status.error, mc::Dim, nullptr, wrap - s(12));
        ImGui::Unindent(s(12));
    }

    bool anyLink = std::any_of(mod->links.begin(), mod->links.end(), [](auto const& l) { return l.second.starts_with("http"); });
    if (anyLink) {
        label(i18n::tr("リンク:"));
        ImGui::Indent(s(12));
        for (auto const& [key, url] : mod->links)
            if (url.starts_with("https://") || url.starts_with("http://")) linkText(key.c_str(), linkLabel(key), url);
        ImGui::Unindent(s(12));
    }
    auto entry = [&](char const* title, std::string const& value) {
        if (value.empty()) return;
        label(title);
        ImGui::Indent(s(12));
        mc::text(value, mc::White, nullptr, wrap - s(12));
        ImGui::Unindent(s(12));
    };
    // Said only when something is wrong: the button above tells the rest.
    if (preferences.extras || (mod->enabled && !mod->loaded && !mod->self))
        entry(i18n::tr("状態:"), std::string(!mod->enabled ? i18n::tr("無効") : (mod->loaded || mod->self) ? i18n::tr("ロード済み") : i18n::tr("未ロード")) + i18n::tr("（切り替えは再起動後に反映）"));
    entry(i18n::tr("ライセンス:"), mod->license);
    entry(i18n::tr("作者:"), mod->author);
    if (preferences.extras) {
        entry(i18n::tr("グループ:"), mod->parent);
        entry(i18n::tr("種類:"), mod->type);
        auto folderLabel=utf8(mod->folder.wstring());
#ifdef BE_PREVIEW
        wchar_t displayRoot[32768]{};
        if(GetEnvironmentVariableW(L"MODMENU_PREVIEW_DISPLAY_ROOT",displayRoot,32768))
            folderLabel=utf8(displayRoot)+"\\"+mod->id;
#endif
        entry(i18n::tr("フォルダー:"), folderLabel);
    }
    if(!mod->dependencies.empty()) {
        label(i18n::tr("前提MOD:"));ImGui::Indent(s(12));
        for(auto const& dependency:mod->dependencies) {
            auto state=dependencyState(catalog,dependency);
            mc::text(dependency+(state==DependencyState::Missing?i18n::tr("  [未導入]"):state==DependencyState::Disabled?i18n::tr("  [無効]"):i18n::tr("  [有効]")),state==DependencyState::Enabled?mc::Gray:mc::Off,nullptr,wrap-s(12));
        }
        ImGui::Unindent(s(12));
    }
    if(preferences.extras && fs::is_directory(mod->folder/L"logs")) {
        ImGui::Dummy({0,s(8)});
        if(mc::button("logs",i18n::tr("ログフォルダーを開く")))openFolder(mod->folder/L"logs");
    }
    if (!mod->readme.empty()) {
        ImGui::Dummy({0, s(10)});
        auto* cdl = ImGui::GetWindowDrawList();
        ImVec2 p  = ImGui::GetCursorScreenPos();
        cdl->AddRectFilled({p.x, p.y}, {p.x + wrap, p.y + px()}, mc::rgb(0xFFFFFF, 50));
        ImGui::Dummy({0, s(6)});
        mc::text("README", mc::Gray);
        md::render(mod->readme, wrap);
    }
    ImGui::Dummy({0, s(8)});
    ImGui::EndChild();
}

// ------------------------------------------------------------------ confirmation (a screen of its own)
void confirmDialog() {
    if (askToggle) {
        ImGui::OpenPopup("##confirm");
        askToggle = false;
    }
    auto* mod = selection();
    auto  vp  = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->Pos);
    ImGui::SetNextWindowSize(vp->Size);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, mc::v4(mc::rgb(0x000000, 0)));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0);
    if (ImGui::BeginPopupModal("##confirm", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground)) {
        auto*  dl = ImGui::GetWindowDrawList();
        ImVec2 c  = vp->GetCenter();
        dl->AddRectFilled(vp->Pos, {vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y}, mc::rgb(0x000000, 200));
        if (!mod) ImGui::CloseCurrentPopup();
        else {
            std::string title = mod->enabled ? mod->name + i18n::tr(" を無効にしますか？") : mod->name + i18n::tr(" を有効にしますか？");
            std::string body  = i18n::tr("変更はゲームを再起動すると反映されます。");
            ImVec2      tz    = mc::measure(title, mc::large()), bz = mc::measure(body);
            mc::say(dl, {c.x - tz.x * .5f, c.y - s(70)}, mc::White, title, mc::large());
            mc::say(dl, {c.x - bz.x * .5f, c.y - s(20)}, mc::Gray, body);
            float w = s(200);
            ImGui::SetCursorScreenPos({c.x - w - s(4), c.y + s(30)});
            if (mc::button("apply", mod->enabled ? i18n::tr("無効にする") : i18n::tr("有効にする"), {w, 0})) {
                changeEnabled(*mod, !mod->enabled, pendingChanges, notice);
                if (notice.empty()) notice = i18n::tr("変更を保存しました。ゲームを再起動すると反映されます。");
                refresh();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SetCursorScreenPos({c.x + s(4), c.y + s(30)});
            if (mc::button("cancel", i18n::tr("キャンセル"), {w, 0}) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

void leaveSubpage() {
    endCapture();
    if (page == Page::Api)
        if (auto* mod = selection(); mod && !api::save(mod->manifestName)) notice = i18n::tr("このMODの設定画面でエラーが起きたため、表示を止めました。");
    page = Page::Mods;
    documents.clear();
    pendingScale = -1;
}
} // namespace

// ------------------------------------------------------------------ public API
#ifdef BE_PREVIEW
bool previewRowCenter(std::string const& id, ImVec2& result) {
    auto it=previewRows.find(id);if(it==previewRows.end())return false;result=it->second;return true;
}
std::string previewSelectionState() {
    return std::string(page==Page::Config||page==Page::Api?"config|":"other|")+selected+"|"+(documents.empty()?"":utf8(documents.front().path.wstring()));
}
#endif
int guiScale(float height) { return std::clamp(int(std::lround(height / 360.f * preferences.scale)), 1, 6); }
void  requestOpen(std::string mod, bool config) {
    {
        std::lock_guard lock(openMutex);
        openTarget       = std::move(mod);
        openTargetConfig = config;
    }
    command.store(1);
}
void  close() { command.store(3); }
void  toggle() { command.store(2); }
bool  isOpen() { return opened.load(); }
bool  needsFrame() { return opened.load() || command.load() != 0; }
bool capturesKeys() { return !capture.key.empty() && !capture.done; }
void feedKey(unsigned vk, bool down) {
    if (!capturesKeys()) return;
    if (down && vk == VK_ESCAPE && capture.chord.empty()) { capture.done = capture.cancelled = true; return; }
    if (down) {
        if (capture.held.insert(vk).second && std::find(capture.chord.begin(), capture.chord.end(), vk) == capture.chord.end()) capture.chord.push_back(vk);
    } else if (capture.held.erase(vk) && capture.held.empty()) capture.done = true;
}
void cancelKeys() { if (capturesKeys()) capture.done = capture.cancelled = true; }
bool  blocksInput() { return opened.load() || native::hasNativeSession(); }
void  abort() {
    opened  = false;
    command = 0;
    native::setOverlayAvailable(false);
}
void deviceLost() {}

void draw(float displayW, float displayH) {
    assets::apply(catalog);
    auto pending = command.exchange(0);
    bool active  = opened.load();
    if (pending == 1 || (pending == 2 && !active)) {
        if (!initialized) {
            preferences.load(settingsPath());
            i18n::select(preferences.language);
            selected    = preferences.selected;
            initialized = true;
        }
        refresh();
        if (active && page == Page::Api) leaveSubpage();
        page   = Page::Mods;
        active = true;
        notice.clear();
        std::string target;
        bool        targetConfig;
        {
            std::lock_guard lock(openMutex);
            target       = std::exchange(openTarget, {});
            targetConfig = std::exchange(openTargetConfig, false);
        }
        if (!target.empty())
            for (auto& mod : catalog)
                if (lower(mod.manifestName) == lower(target) || lower(mod.id) == lower(target)) {
                    selected = mod.id;
                    if (targetConfig) configure(mod);
                    break;
                }
#ifdef BE_PREVIEW
        // Lets the preview tool capture a specific page.
        wchar_t previewPage[64]{}, previewMod[256]{};
        if (GetEnvironmentVariableW(L"MODMENU_PREVIEW_SELECT", previewMod, 256)) selected = utf8(previewMod);
        if (GetEnvironmentVariableW(L"MODMENU_PREVIEW_PAGE", previewPage, 64)) {
            std::wstring_view v(previewPage);
            if (v == L"prefs") page = Page::Preferences;
            else if (v == L"config" && selection()) {
                documents = openConfigs(*selection());
                page      = Page::Config;
            } else if (v == L"confirm") askToggle = true;
            else if(v==L"pending" && selection()){changeEnabled(*selection(),!selection()->enabled,pendingChanges,notice);refresh();}
            else if (v == L"filters") showFilters = true;
        }
#endif
    } else if (pending == 3 || (pending == 2 && active)) {
        if (active && page == Page::Api) leaveSubpage();
        active = false;
        persist();
    }
    opened = active;
    native::menuApplied(active);
    if (!active) {
        // Work that must wait until the menu is gone (opening a mod's own menu).
        auto work = std::exchange(afterClose, {});
        for (auto& f : work) f();
        return;
    }

    unit = float(guiScale(displayH));
    ImGui::GetIO().FontGlobalScale = 1.f;
    mc::applyStyle();

    // ImGui has already closed a popup with this Esc: what was open in the last frame counts.
    static bool popupOpen{};
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !popupOpen) {
        if (page == Page::Api && apiQuery[0]) {   // empties the search first; the field does it itself while it is being typed in
            if (!ImGui::GetIO().WantTextInput) apiQuery[0] = 0;
        }
        else if (page != Page::Mods) leaveSubpage();
        else close();
    }

    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({displayW, displayH});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::Begin("##BE", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground
                     | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar();
    auto* dl = ImGui::GetWindowDrawList();
    // Backdrop: the game stays visible through a dark veil, a little darker at the edges.
#ifdef BE_PREVIEW
    if(!GetEnvironmentVariableW(L"MODMENU_PREVIEW_TRANSPARENT",nullptr,0))
#endif
    {
        dl->AddRectFilled({0, 0}, {displayW, displayH}, mc::rgb(0x000000, 170));
        dl->AddRectFilledMultiColor({0, 0}, {displayW, displayH * .18f}, mc::rgb(0, 70), mc::rgb(0, 70), mc::rgb(0, 0), mc::rgb(0, 0));
    }

    float  margin = std::max(s(24), (displayW - s(1400)) * .5f);
    ImVec2 min{margin, 0}, max{displayW - margin, displayH};
    float  headerH = s(54), footerH = s(64);

    // Title, centered over the content.
    std::string title = "ModMenu";
    if (page == Page::Config || page == Page::Api) {
        auto* mod = selection();
        title     = (mod ? mod->name : std::string("MOD")) + i18n::tr(" の設定");
        if (page == Page::Api && mod)
            if (auto screen = apiScreen(*mod); screen && !screen->title.empty()) title = screen->title;
    } else if (page == Page::Preferences) title = i18n::tr("メニューの設定");
    ImVec2 tz = mc::measure(title, mc::strong());
    mc::say(dl, {std::round((displayW - tz.x) * .5f), std::round((headerH - tz.y) * .5f + s(4))}, mc::White, title, mc::strong());
    if (page == Page::Mods) {
        std::string hint = i18n::tr("Esc で閉じる / MODをダブルクリックして設定");
        ImVec2      hz   = mc::measure(hint);
        if (hz.x < (max.x - min.x - tz.x) * .5f - s(20)) mc::say(dl, {max.x - hz.x, std::round((headerH - hz.y) * .5f + s(4))}, mc::Dim, hint);
    }
    float side = mc::buttonHeight();

    ImVec2 bodyMin{min.x, headerH + s(8)}, bodyMax{max.x, displayH - footerH - (notice.empty() ? 0 : mc::body()->FontSize + s(10))};
    if(!pendingChanges.empty())bodyMax.y-=side+s(8);
    if (page == Page::Mods) {
        auto& io=ImGui::GetIO();
        if(io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F,false))focusSearch=true;
        auto visible = visibleMods();
        if(!io.WantTextInput && !ImGui::IsPopupOpen("",ImGuiPopupFlags_AnyPopupId) && !visible.empty()) {
            auto current=std::find_if(visible.begin(),visible.end(),[](auto i){return catalog[i].id==selected;});
            int index=current==visible.end()?0:int(current-visible.begin());
            int delta=ImGui::IsKeyPressed(ImGuiKey_DownArrow)?1:ImGui::IsKeyPressed(ImGuiKey_UpArrow)?-1:0;
            if(delta){index=std::clamp(index+delta,0,int(visible.size())-1);selected=catalog[visible[index]].id;keyboardSelection=selected;persist();}
            if(ImGui::IsKeyPressed(ImGuiKey_Enter,false) && selection())openConfiguration(*selection());
        }
        if (!visible.empty() && std::none_of(visible.begin(), visible.end(), [](auto i) { return catalog[i].id == selected; })) selected = catalog[visible.front()].id;
        float gap   = s(28);
        float leftW = std::round((bodyMax.x - bodyMin.x - gap) * .47f);
        modList(bodyMin, {bodyMin.x + leftW, bodyMax.y});
        details({bodyMin.x + leftW + gap, bodyMin.y}, bodyMax);
    } else if (page == Page::Config) configPage(bodyMin, bodyMax);
    else if (page == Page::Api) apiPage(bodyMin, bodyMax);
    else preferencesPage(bodyMin, bodyMax);

    if(!pendingChanges.empty()) {
        float y=displayH-footerH-side-s(8);
        std::string summary=i18n::tr("再起動待ち: ");for(auto const& [id,change]:pendingChanges)summary+=change.mod.name+" ";
        mc::say(dl,{min.x,y+s(7)},mc::Gold,mc::fit(mc::body(),summary,max.x-min.x-s(180)));
        ImGui::SetCursorScreenPos({max.x-s(170),y});
        if(mc::button("undo-pending",i18n::tr("変更を取り消す"),{s(170),side})) {undoChanges(pendingChanges,notice);refresh();}
    }
    // Footer: centered row of buttons, notice above it.
    float fy = displayH - footerH + std::round((footerH - side) * .5f);
    std::vector<std::tuple<char const*, std::string, bool, std::function<void()>>> buttons;
    if (page == Page::Mods) {
        buttons.push_back({"updates",bulkChecking?i18n::tr("一括確認中..."):i18n::tr("すべて更新確認"),!bulkChecking,[]{checkAllUpdates();}});
        buttons.push_back({"modsdir", i18n::tr("MODフォルダーを開く"), true, [] { openFolder(directory().parent_path()); }});
        buttons.push_back({"prefs", i18n::tr("メニュー設定"), true, [] { page = Page::Preferences; }});
        buttons.push_back({"reload", i18n::tr("再読み込み"), true, [] {
                               refresh();
                               notice = i18n::tr("MODの一覧を再読み込みしました。");
                           }});
        buttons.push_back({"done", i18n::tr("完了"), true, [] { close(); }});
    } else if (page == Page::Config) {
        bool dirty = std::any_of(documents.begin(), documents.end(), [](auto const& d) { return d.dirty; });
        buttons.push_back({"cancel", i18n::tr("キャンセル"), true, [] {
                               leaveSubpage();
                               notice.clear();
                           }});
        buttons.push_back({"save", i18n::tr("保存して戻る"), dirty, [] {
                               if (saveConfigs(documents, notice)) leaveSubpage();
                           }});
    } else buttons.push_back({"back", i18n::tr("完了"), true, [] { leaveSubpage(); }});
    float bw    = std::min(s(page == Page::Mods ? 180 : page == Page::Config ? 300 : 400), std::floor((max.x - min.x) / float(buttons.size()) - s(8)));
    float total = buttons.size() * bw + (buttons.size() - 1) * s(8);
    float x     = std::round((displayW - total) * .5f);
    for (auto& [id, text, enabled, action] : buttons) {
        ImGui::SetCursorScreenPos({x, fy});
        if (mc::button(id, text, {bw, side}, enabled)) action();
        x += bw + s(8);
    }
    if (!notice.empty()) {
        ImVec2 nz = mc::measure(notice);
        mc::say(dl, {std::round((displayW - nz.x) * .5f), fy - nz.y - s(8)}, mc::rgb(0xFFFF55), notice);
    }

    confirmDialog();
    popupOpen = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    ImGui::End();
}
} // namespace be::ui
