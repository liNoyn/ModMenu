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
float s(float value) { return value * unit; }
// One "pixel" of the classic look: crisp edges at every scale.
float px() { return std::max(1.f, std::floor(unit * 1.5f)); }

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
constexpr ImU32 StoneHi = rgb(0xA6A6A6);
constexpr ImU32 StoneLo = rgb(0x464646);

ImFont* font(int role) {
    auto& fonts = ImGui::GetIO().Fonts->Fonts;
    return role < fonts.Size ? fonts[role] : ImGui::GetFont();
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
    float o = px();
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
    float o = px();
    dl->AddRectFilled(a, b, hovered ? White : Black);
    ImVec2 ia{a.x + o, a.y + o}, ib{b.x - o, b.y - o};
    if (!enabled) {
        dl->AddRectFilled(ia, ib, rgb(0x2C2C2C));
        return;
    }
    dl->AddRectFilled(ia, ib, Stone);
    dl->AddRectFilled(ia, {ib.x, ia.y + o}, StoneHi);
    dl->AddRectFilled(ia, {ia.x + o, ib.y}, rgb(0x8E8E8E));
    dl->AddRectFilled({ia.x, ib.y - o * 1.5f}, ib, StoneLo);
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

float buttonHeight() { return std::round(s(36)); }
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
    ImVec2 tp{std::round(a.x + (size.x - ts.x) * .5f), std::round(a.y + (size.y - ts.y) * .5f - px() * .5f)};
    if (!enabled) dl->AddText(tp, rgb(0xA0A0A0), t.c_str());
    else say(dl, body(), body()->FontSize, tp, h.hovered && ink == White ? Warm : ink, t.c_str());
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
    ImVec2 tp{std::round(a.x + (size.x - w) * .5f), std::round(a.y + (size.y - body()->FontSize) * .5f - px() * .5f)};
    say(dl, body(), body()->FontSize, tp, h.hovered ? Warm : White, prefix.c_str());
    say(dl, body(), body()->FontSize, {tp.x + measure(prefix).x, tp.y}, valueInk, value.c_str());
    return h.pressed;
}

// Square button with a drawn glyph.
bool glyphButton(char const* id, float side, std::function<void(ImDrawList*, ImVec2, float, ImU32)> const& glyph, bool active = false) {
    ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + side, a.y + side};
    Hit    h = hit(id, {side, side}, true);
    auto*  dl = ImGui::GetWindowDrawList();
    stone(dl, a, b, h.hovered || active, true);
    glyph(dl, {(a.x + b.x) * .5f, (a.y + b.y) * .5f - px() * .5f}, side, h.hovered ? Warm : White);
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

bool field(char const* id, char* buffer, std::size_t size, char const* hint, float width) {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {s(8), std::round((buttonHeight() - body()->FontSize) * .5f)});
    ImGui::PushStyleColor(ImGuiCol_FrameBg, v4(Black));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, v4(Black));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, v4(Black));
    ImGui::PushStyleColor(ImGuiCol_Border, v4(Gray));
    ImGui::SetNextItemWidth(width);
    graphics::noteText(buffer);
    bool changed = ImGui::InputTextWithHint(id, hint, buffer, size);
    if (ImGui::IsItemActive()) ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), White, 0, 0, px());
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar();
    return changed;
}

// Dark list area with a light rule above and a dark rule below.
void well(ImDrawList* dl, ImVec2 a, ImVec2 b) {
    float o = px();
    dl->AddRectFilled(a, b, Well);
    dl->AddRectFilled({a.x, a.y - o}, {b.x, a.y}, rgb(0x000000, 200));
    dl->AddRectFilled({a.x, a.y}, {b.x, a.y + o}, rgb(0xFFFFFF, 40));
    dl->AddRectFilled({a.x, b.y - o}, {b.x, b.y}, rgb(0xFFFFFF, 40));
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
    st.PopupBorderSize  = px() * 1.5f;
    st.FrameBorderSize  = px();
    st.WindowPadding    = {s(10), s(8)};
    st.FramePadding     = {s(8), s(6)};
    st.ItemSpacing      = {s(6), s(6)};
    st.ItemInnerSpacing = {s(6), s(6)};
    st.CellPadding      = {s(4), s(2)};
    st.ScrollbarSize    = std::round(s(7));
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
    c[ImGuiCol_ScrollbarBg]          = v4(rgb(0x000000, 160));
    c[ImGuiCol_ScrollbarGrab]        = v4(rgb(0x808080));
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
std::map<std::string, std::string> apiText;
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
            float   fs = side * .55f;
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
float tagSize() { return std::round(mc::body()->FontSize * .78f); }
float tagHeight() { return tagSize() + std::round(s(4)); }
float tagWidth(Tag const& t) { return mc::body()->CalcTextSizeA(tagSize(), FLT_MAX, 0, t.label.c_str()).x + std::round(s(8)); }
// Draws labels left to right from p; stops before maxX. Returns the x after the last one.
float drawTags(ImDrawList* dl, std::vector<Tag> const& tags, ImVec2 p, float maxX) {
    float x = std::round(p.x), y = std::round(p.y), size = tagSize(), h = tagHeight();
    for (auto const& t : tags) {
        float w = std::round(tagWidth(t));
        if (x + w > maxX) break;
        dl->AddRectFilled({x, y}, {x + w, y + h}, t.fill);
        dl->AddRect({x, y}, {x + w, y + h}, t.edge, 0, 0, px());
        dl->AddText(mc::body(), size, {x + std::round(s(4)), std::round(y + (h - size) * .5f)}, t.ink, t.label.c_str());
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

// One option: label (and description) on the left, control on the right. Hovered rows light up.
template <class F>
void optionRow(Column const& c, char const* id, std::string const& label, std::string const& description, std::string const& tip, F&& control) {
    ImGui::PushID(id);
    auto*  dl     = ImGui::GetWindowDrawList();
    float  ctrlW  = std::min(s(300), c.width * .42f);
    float  y0     = ImGui::GetCursorPosY();
    ImVec2 origin{ImGui::GetWindowPos().x + c.x0 - ImGui::GetScrollX(), ImGui::GetCursorScreenPos().y};
    dl->ChannelsSplit(2);
    dl->ChannelsSetCurrent(1);
    float textW = c.width - ctrlW - s(24);
    ImGui::SetCursorPos({c.x0 + s(8), y0 + std::round((mc::buttonHeight() - mc::body()->FontSize) * .5f) + s(4)});
    ImGui::BeginGroup();
    mc::text(label, mc::White, nullptr, textW);
    mc::tooltip(tip);
    if (!description.empty()) mc::text(description, mc::Dim, nullptr, textW);
    ImGui::EndGroup();
    float textBottom = ImGui::GetItemRectMax().y;
    ImGui::SetCursorPos({c.x0 + c.width - ctrlW - s(6), y0 + s(4)});
    ImGui::BeginGroup();
    ImGui::SetNextItemWidth(ctrlW);
    control(ctrlW);
    ImGui::EndGroup();
    float bottom = std::max(textBottom, ImGui::GetItemRectMax().y) + s(4);
    dl->ChannelsSetCurrent(0);
    if (ImGui::IsMouseHoveringRect(origin, {origin.x + c.width, bottom}, false)) dl->AddRectFilled(origin, {origin.x + c.width, bottom}, mc::rgb(0xFFFFFF, 18));
    dl->ChannelsMerge();
    ImGui::SetCursorScreenPos({origin.x, bottom + s(2)});
    ImGui::Dummy({c.width, 0});
    ImGui::PopID();
}

bool onOff(char const* id, bool& value, float width, bool enabled = true) {
    if (!enabled) {
        mc::button(id, value ? i18n::tr("オン") : i18n::tr("オフ"), {width, 0}, false);
        return false;
    }
    if (mc::cycle(id, "", value ? i18n::tr("オン") : i18n::tr("オフ"), value ? mc::On : mc::Off, {width, 0})) {
        value = !value;
        return true;
    }
    return false;
}

// Classic-looking inputs: black field, gray edge.
void pushInputStyle() {
    ImGui::PushStyleColor(ImGuiCol_Border, mc::v4(mc::Gray));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, mc::v4(mc::Black));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {s(8), std::round((mc::buttonHeight() - mc::body()->FontSize) * .5f) - px()});
}
void popInputStyle() {
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
}
// Slider drawn as a dark track with a stone handle.
bool slider(char const* id, double& v, double lo, double hi, char const* format) {
    ImGui::PushStyleColor(ImGuiCol_FrameBg, mc::v4(mc::rgb(0x202020)));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, mc::v4(mc::rgb(0x2A2A2A)));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, mc::v4(mc::rgb(0x2A2A2A)));
    ImGui::PushStyleColor(ImGuiCol_Border, mc::v4(mc::Black));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {s(8), std::round((mc::buttonHeight() - mc::body()->FontSize) * .5f) - px()});
    ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, s(14));
    bool changed = ImGui::SliderScalar(id, ImGuiDataType_Double, &v, &lo, &hi, format);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(4);
    return changed;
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
                int n = int(std::llround(std::clamp(v, lo, hi))), a = int(std::ceil(lo)), b = int(std::floor(hi));
                ImGui::PushStyleColor(ImGuiCol_FrameBg, mc::v4(mc::rgb(0x202020)));
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {s(8), std::round((mc::buttonHeight() - mc::body()->FontSize) * .5f) - px()});
                moved = ImGui::SliderInt("##number", &n, a, b, safeFormat(format, true).c_str());
                ImGui::PopStyleVar();
                ImGui::PopStyleColor();
                v = n;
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
    Column column = centered(s(900));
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

// Settings registered by the mod itself through ModMenuApi. Values are read
// and written through its callbacks as they change.
void apiPage(ImVec2 a, ImVec2 b) {
    auto* mod = selection();
    auto* dl  = ImGui::GetWindowDrawList();
    auto  screen = mod ? api::screen(mod->manifestName) : std::nullopt;
    float top = a.y;
    if (screen && screen->categories.size() > 1) {
        std::vector<std::string> names;
        for (auto const& c : screen->categories) names.push_back(c.id == "general" && c.title.empty() ? i18n::tr("一般") : c.title);
        apiCategory = std::clamp(apiCategory, 0, int(names.size()) - 1);
        tabs(a, b, names, apiCategory);
        top += mc::buttonHeight() + s(10);
    }
    mc::well(dl, {a.x - s(16), top}, {b.x + s(16), b.y});
    ImGui::SetCursorScreenPos({a.x, top + s(6)});
    ImGui::BeginChild("api-options", {b.x - a.x, b.y - top - s(10)});
    Column c = centered(s(900));
    if (!mod || !screen) {
        ImGui::SetCursorPosX(c.x0);
        mc::text(i18n::tr("このMODの設定画面は利用できません。"), mc::Gray);
    } else if (screen->failed) {
        ImGui::SetCursorPosX(c.x0);
        mc::text(i18n::tr("このMODの設定画面でエラーが起きたため、表示を止めました。"), mc::Off, nullptr, c.width);
    } else {
        auto const& category = screen->categories[std::size_t(std::clamp(apiCategory, 0, int(screen->categories.size()) - 1))];
        bool ok = true;
        for (auto const& o : category.options) {
            if (!ok) break;
            using Kind = api::Option::Kind;
            if (o.kind == Kind::Header) { groupTitle(c, o.label); continue; }
            optionRow(c, o.id.c_str(), o.label, {}, o.tooltip, [&](float width) {
                switch (o.kind) {
                case Kind::Bool: {
                    bool v{};
                    if (!(ok = api::getBool(o, v))) return;
                    if (onOff("##b", v, width)) ok = api::setBool(o, v);
                    break;
                }
                case Kind::Int: {
                    std::int64_t v{};
                    if (!(ok = api::getInt(o, v))) return;
                    ImGui::SetNextItemWidth(width);
                    bool moved;
                    if (o.imin < o.imax) {
                        double d = double(v);
                        moved = slider("##i", d, double(o.imin), double(o.imax), "%.0f");
                        v = std::clamp<std::int64_t>(std::llround(d), o.imin, o.imax);
                    } else {
                        pushInputStyle();
                        moved = ImGui::InputScalar("##i", ImGuiDataType_S64, &v);
                        popInputStyle();
                    }
                    if (moved) ok = api::setInt(o, v);
                    break;
                }
                case Kind::Float: {
                    double v{};
                    if (!(ok = api::getFloat(o, v))) return;
                    ImGui::SetNextItemWidth(width);
                    if (slider("##f", v, o.fmin, o.fmax, safeFormat(o.format, false).c_str())) {
                        if (o.step > 0) v = std::clamp(o.fmin + std::round((v - o.fmin) / o.step) * o.step, o.fmin, o.fmax);
                        ok = api::setFloat(o, v);
                    }
                    break;
                }
                case Kind::String: {
                    auto& text = apiText[mod->manifestName + "/" + o.id];
                    ImGui::SetNextItemWidth(width);
                    pushInputStyle();
                    std::vector<char> buffer(o.maxBytes + 1, 0);
                    std::memcpy(buffer.data(), text.data(), std::min<std::size_t>(text.size(), o.maxBytes));
                    bool edited = ImGui::InputText("##s", buffer.data(), o.maxBytes);
                    bool active = ImGui::IsItemActive();
                    popInputStyle();
                    if (edited) { text = buffer.data(); ok = api::setString(o, text); }
                    else if (!active) ok = api::getString(o, text);
                    graphics::noteText(text);
                    break;
                }
                case Kind::Enum: {
                    std::int64_t v{};
                    if (!(ok = api::getInt(o, v))) return;
                    auto n = std::int64_t(o.choices.size());
                    auto shown = v >= 0 && v < n ? o.choices[std::size_t(v)] : std::to_string(v);
                    if (mc::cycle("##e", "", shown, mc::White, {width, 0})) ok = api::setInt(o, ((v + 1) % n + n) % n);
                    else if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) ok = api::setInt(o, ((v - 1) % n + n) % n);
                    break;
                }
                case Kind::Button:
                    if (mc::button("##a", o.label, {width, 0})) ok = api::click(o);
                    break;
                default: break;
                }
            });
        }
        if (!ok) {
            api::markFailed(mod->manifestName);
            notice = i18n::tr("このMODの設定画面でエラーが起きたため、表示を止めました。");
        }
    }
    ImGui::Dummy({0, s(10)});
    ImGui::EndChild();
}

void preferencesPage(ImVec2 a, ImVec2 b) {
    mc::well(ImGui::GetWindowDrawList(), {a.x - s(16), a.y}, {b.x + s(16), b.y});
    ImGui::SetCursorScreenPos({a.x, a.y + s(6)});
    ImGui::BeginChild("preferences", {b.x - a.x, b.y - a.y - s(10)});
    Column c       = centered(s(860));
    bool   changed = false;
    optionRow(c,"language",i18n::tr("言語"),i18n::tr("表示言語を変更します。ゲーム追従が利用できない場合はWindowsの言語を使います。"),{},[&](float w){
        auto const& code=preferences.language;
        char const* name=code=="ja_JP"?"日本語":code=="en_US"?"English":code=="zh_CN"?"简体中文":i18n::tr("ゲームに合わせる");
        if(mc::button("language-choice",name,{w,0})) {
            preferences.language=code=="auto"?"ja_JP":code=="ja_JP"?"en_US":code=="en_US"?"zh_CN":"auto";
            i18n::select(preferences.language);changed=true;
        }
    });
    auto   flag    = [&](char const* id, char const* label, char const* description, bool& value) {
        optionRow(c, id, label, description, {}, [&](float w) { changed |= onOff("##v", value, w); });
    };
    groupTitle(c,i18n::tr("メニューの接続"));
    ImGui::SetCursorPosX(c.x0);mc::text(native::menuStatus(),mc::Gray,nullptr,c.width);
    optionRow(c,"fallback",i18n::tr("ボタン未追加時の代替キー"),i18n::tr("初期状態はオフ。ボタンの追加を確認できない場合だけ有効です。"),{},[&](float w){
        std::string label=preferences.fallbackKey?"F"+std::to_string(preferences.fallbackKey-VK_F1+1):i18n::tr("オフ");
        if(mc::button("fallback-key",label,{w,0})) {
            preferences.fallbackKey=preferences.fallbackKey==0?VK_F6:preferences.fallbackKey==VK_F10?0:preferences.fallbackKey+1;changed=true;
        }
    });
    groupTitle(c, i18n::tr("一覧"));
    flag("libs", i18n::tr("ライブラリを表示"), i18n::tr("他のMODが使う前提MODも一覧に出します。"), preferences.libraries);
    flag("disabled", i18n::tr("無効なMODを表示"), i18n::tr("無効にしたMODも一覧に残します。"), preferences.disabled);
    flag("unloaded", i18n::tr("未ロードのMODを表示"), i18n::tr("読み込まれていないMODも一覧に出します。"), preferences.unloaded);
    flag("badges", i18n::tr("ラベルを表示"), i18n::tr("名前の下に Update・Disabled・LeviLamina などを表示します。"), preferences.badges);
    groupTitle(c, i18n::tr("検索と操作"));
    flag("search", i18n::tr("説明文も検索"), i18n::tr("MOD名に加えて説明文からも探します。"), preferences.searchDescriptions);
    flag("remember", i18n::tr("選んだMODを記憶"), i18n::tr("次に開いたとき前回のMODを選んだ状態にします。"), preferences.remember);
    groupTitle(c, i18n::tr("画面"));
    if (pendingScale < 0) pendingScale = float(preferences.scale);
    optionRow(c, "scale", i18n::tr("表示サイズ"), i18n::tr("ドラッグを離したときに反映します。"), {}, [&](float w) {
        double v = pendingScale;
        ImGui::SetNextItemWidth(w);
        if (slider("##scale", v, .75, 1.75, "%.2f")) pendingScale = float(v);
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            preferences.scale = pendingScale;
            changed           = true;
        }
    });
    optionRow(c, "keys", i18n::tr("操作"), i18n::tr("Mods ボタンで開きます。上下キーで選択、Enterで設定、Ctrl+Fで検索、Escで戻ります。ダブルクリックでも設定を開けます。"), {}, [](float) {});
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
// (API), a screen it registered (API), its menu hotkey ("open"), then its
// JSON files.
enum class ConfigAction { None, External, Screen, Hotkey, Files };
ConfigAction configAction(Mod const& mod) {
    if (api::hasExternal(mod.manifestName)) return ConfigAction::External;
    if (api::screen(mod.manifestName)) return ConfigAction::Screen;
    if (mod.configDisabled) return ConfigAction::None;
    if (mod.open.is_object() && mod.open.contains("hotkey")) return ConfigAction::Hotkey;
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
        page = Page::Api;
        apiCategory = 0;
        apiText.clear();
        notice.clear();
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
    float  iconS  = std::round(s(40));
    float  lineH  = mc::body()->FontSize;
    float  height = std::max(iconS + s(10), s(4) + lineH + s(4) + tagHeight() + s(3) + lineH + s(6));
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

    ImVec2 ip{a.x + s(5), a.y + s(5)};
    drawIcon(dl, mod, ip, iconS);
    float tx = ip.x + iconS + s(8), right = b.x - s(6);
    dl->PushClipRect(a, {right, b.y}, true);
    // Line 1: name and version.
    float y    = a.y + s(4);
    auto  name = mc::fit(mc::body(), mod.name, (right - tx) * .7f);
    mc::say(dl, {tx, y}, mod.enabled ? mc::White : mc::Gray, name);
    if (!mod.version.empty()) {
        float vx = tx + mc::measure(name).x + s(8);
        mc::say(dl, {vx, y}, mc::Dim, mc::fit(mc::body(), mod.version, std::max(0.f, right - vx)));
    }
    y += lineH + s(4);
    // Line 2: chips. Line 3: description (two lines when there are no chips).
    auto tags = preferences.badges ? tagsFor(mod) : std::vector<Tag>{};
    if (!tags.empty()) {
        drawTags(dl, tags, {tx, y}, right);
        y += tagHeight() + s(3);
    }
    auto desc = descriptionFor(mod);
    std::replace(desc.begin(), desc.end(), '\n', ' ');
    if (!tags.empty()) mc::say(dl, {tx, y}, mc::Dim, mc::fit(mc::body(), desc, right - tx));
    else {
        dl->PushClipRect({tx, y}, {right, std::min(b.y - s(2), y + lineH * 2 + s(2))}, true);
        mc::say(dl, mc::body(), lineH, {tx, y}, mc::Dim, desc.c_str(), right - tx);
        dl->PopClipRect();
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
    mc::tooltip(i18n::tr("並び替えと絞り込み"));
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
        if (changed) persist();
        y += (side + s(6)) * 2 + s(2);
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
    mc::text(title, mc::Gray);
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
    float lineH = font->FontSize + s(3), x = 0, y = 0;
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
    float iconS = std::round(s(64)), side = mc::buttonHeight();
    drawIcon(dl, *mod, a, iconS);
    float tx = a.x + iconS + s(10), right = b.x - side - s(10);
    // Name + version, then author, then the chips on their own line.
    auto  name = mc::fit(mc::strong(), mod->name, (right - tx) * .7f);
    mc::say(dl, {tx, a.y - s(2)}, mc::White, name, mc::strong());
    if (!mod->version.empty()) {
        float vx = tx + mc::measure(name, mc::strong()).x + s(8);
        mc::say(dl, {vx, a.y - s(2)}, mc::Dim, mc::fit(mc::body(), mod->version, std::max(0.f, right - vx)));
    }
    float ly = a.y - s(2) + mc::body()->FontSize + s(2);
    mc::say(dl, {tx, ly}, mc::Dim, mc::fit(mc::body(), i18n::tr("作者: ") + (mod->author.empty() ? std::string(i18n::tr("不明")) : mod->author), right - tx));
    ly += mc::body()->FontSize + s(4);
    if (preferences.badges) drawTags(dl, tagsFor(*mod), {tx, ly}, right);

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
    // The mod's own menu and its settings files, when both exist.
    if (action == ConfigAction::Hotkey || action == ConfigAction::External) {
        label(i18n::tr("設定:"));
        ImGui::Indent(s(12));
        std::string key;
        keys::Chord chord;
        std::string error;
        if (action == ConfigAction::Hotkey && openChord(*mod, chord, error)) key = "  (" + chord.text + ")";
        if (mc::button("open-menu", openLabel(*mod) + key)) configure(*mod);
        if (!mod->configs.empty() && !mod->configDisabled) {
            ImGui::SameLine(0, s(6));
            if (mc::button("open-files", i18n::tr("設定ファイルを編集"))) openFiles(*mod);
        }
        ImGui::Unindent(s(12));
    }
    if (!mod->commands.empty()) {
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
    } else if (!status.error.empty()) {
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
    entry(i18n::tr("状態:"), std::string(!mod->enabled ? i18n::tr("無効") : (mod->loaded || mod->self) ? i18n::tr("ロード済み") : i18n::tr("未ロード")) + i18n::tr("（切り替えは再起動後に反映）"));
    entry(i18n::tr("ライセンス:"), mod->license);
    entry(i18n::tr("作者:"), mod->author);
    entry(i18n::tr("グループ:"), mod->parent);
    entry(i18n::tr("種類:"), mod->type);
    auto folderLabel=utf8(mod->folder.wstring());
#ifdef BE_PREVIEW
    wchar_t displayRoot[32768]{};
    if(GetEnvironmentVariableW(L"MODMENU_PREVIEW_DISPLAY_ROOT",displayRoot,32768))
        folderLabel=utf8(displayRoot)+"\\"+mod->id;
#endif
    entry(i18n::tr("フォルダー:"), folderLabel);
    if(!mod->dependencies.empty()) {
        label(i18n::tr("前提MOD:"));ImGui::Indent(s(12));
        for(auto const& dependency:mod->dependencies) {
            auto state=dependencyState(catalog,dependency);
            mc::text(dependency+(state==DependencyState::Missing?i18n::tr("  [未導入]"):state==DependencyState::Disabled?i18n::tr("  [無効]"):i18n::tr("  [有効]")),state==DependencyState::Enabled?mc::Gray:mc::Off,nullptr,wrap-s(12));
        }
        ImGui::Unindent(s(12));
    }
    if(fs::is_directory(mod->folder/L"logs")) {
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
    return std::string(page==Page::Config?"config|":"other|")+selected+"|"+(documents.empty()?"":utf8(documents.front().path.wstring()));
}
#endif
float fontScale(float height) { return std::clamp(height / 850.f, .72f, 1.7f) * float(preferences.scale); }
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

    unit = fontScale(displayH);
    ImGui::GetIO().FontGlobalScale = 1.f;
    mc::applyStyle();

    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        if (page != Page::Mods) leaveSubpage();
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
        dl->AddRectFilled({0, 0}, {displayW, displayH}, mc::rgb(0x000000, 140));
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
            if (auto screen = api::screen(mod->manifestName); screen && !screen->title.empty()) title = screen->title;
    } else if (page == Page::Preferences) title = i18n::tr("メニューの設定");
    ImVec2 tz = mc::measure(title, mc::strong());
    mc::say(dl, {std::round((displayW - tz.x) * .5f), std::round((headerH - tz.y) * .5f + s(4))}, mc::White, title, mc::strong());
    if (page == Page::Mods) {
        std::string hint = i18n::tr("Esc で閉じる / MODをダブルクリックして設定");
        ImVec2      hz   = mc::measure(hint);
        mc::say(dl, {max.x - hz.x, std::round((headerH - hz.y) * .5f + s(4))}, mc::Dim, hint);
    }
    float side = mc::buttonHeight();
    ImGui::SetCursorScreenPos({max.x - side, std::round((headerH - side) * .5f + s(4))});
    if (page != Page::Mods) {
        if (mc::glyphButton("close", side, mc::cross)) leaveSubpage();
        mc::tooltip(i18n::tr("戻る (Esc)"));
    }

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
    float bw    = std::round(s(page == Page::Mods ? 180 : 240));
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
    ImGui::End();
}
} // namespace be::ui
