// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <utility>
#include <imgui.h>

// Dark clock-tower look for the settings menu. Everything is drawn from shapes; the only
// external asset is an optional font the player puts into theme/fonts.
namespace MM3D::Theme {

constexpr ImU32 Accent = IM_COL32(111, 134, 232, 255);
constexpr ImU32 Frame = IM_COL32(39, 53, 122, 255);
constexpr ImU32 TextColor = IM_COL32(223, 228, 255, 255);
constexpr ImU32 Dim = IM_COL32(143, 154, 200, 255);
constexpr ImU32 Gold = IM_COL32(255, 233, 184, 255);
constexpr ImU32 Red = IM_COL32(142, 21, 38, 255);

struct Fonts {
    ImFont* body{};
    ImFont* heading{};
    ImFont* title{};
    // The area name shown in the game: the same font baked at several sizes, so it can be
    // drawn at its real size without scaling (scaling is what makes text soft).
    static constexpr int PlaceCount = 7;
    std::array<ImFont*, PlaceCount> place{};
    std::array<float, PlaceCount> place_size{};
    // The baked font closest to the wanted size, nullptr if none was loaded.
    ImFont* PlaceFor(float wanted, float& baked) const {
        ImFont* best{};
        float best_gap = 1e9f;
        for (int i = 0; i < PlaceCount; ++i) {
            if (!place[i]) continue;
            const float gap = std::abs(std::log(wanted / place_size[i]));
            if (gap < best_gap) { best_gap = gap; best = place[i]; baked = place_size[i]; }
        }
        return best;
    }
};

// Only what the area names need: basic Latin, German umlauts, ß, é and the middle dot.
inline const ImWchar* PlaceRanges() {
    static const ImWchar ranges[] = {0x0020, 0x007e, 0x00b7, 0x00b7, 0x00c4, 0x00c4, 0x00d6, 0x00d6,
                                     0x00dc, 0x00dc, 0x00df, 0x00df, 0x00e4, 0x00e4, 0x00e9, 0x00e9,
                                     0x00f6, 0x00f6, 0x00fc, 0x00fc, 0};
    return ranges;
}

// Latin letters, punctuation and dots; the decorative font only has basic Latin.
inline const ImWchar* Ranges() {
    static const ImWchar ranges[] = {0x0020, 0x00ff, 0x0100, 0x017f, 0x2010, 0x2027, 0};
    return ranges;
}

// Either path may be null. Glyphs missing in the first font come from the fallback.
inline Fonts LoadFonts(ImGuiIO& io, const char* font, const char* fallback) {
    const auto load = [&](float size, const ImWchar* ranges = Ranges()) -> ImFont* {
        ImFont* result{};
        ImFontConfig config;
        config.OversampleH = 2;
        if (font)
            result = io.Fonts->AddFontFromFileTTF(font, size, &config, ranges);
        if (fallback) {
            ImFontConfig extra = config;
            extra.MergeMode = result != nullptr;
            ImFont* added = io.Fonts->AddFontFromFileTTF(fallback, size, &extra, ranges);
            if (!result)
                result = added;
        } else if (result) {
            ImFontConfig extra;
            extra.MergeMode = true;
            extra.SizePixels = std::floor(size * .72f);
            io.Fonts->AddFontDefault(&extra);
        }
        if (!result) {
            ImFontConfig plain;
            plain.SizePixels = std::floor(size * .72f);
            result = io.Fonts->AddFontDefault(&plain);
        }
        return result;
    };
    Fonts fonts;
    fonts.body = load(19.f);
    fonts.heading = load(24.f);
    fonts.title = load(34.f);
    constexpr float place_sizes[Fonts::PlaceCount] = {36.f, 48.f, 62.f, 80.f, 104.f, 136.f, 180.f};
    for (int i = 0; i < Fonts::PlaceCount; ++i) {
        fonts.place_size[i] = place_sizes[i];
        fonts.place[i] = load(place_sizes[i], PlaceRanges());
    }
    return fonts;
}

inline ImVec4 Color(int r, int g, int b, int a = 255) {
    return ImVec4(r / 255.f, g / 255.f, b / 255.f, a / 255.f);
}

inline void ApplyStyle(ImGuiStyle& style) {
    style.WindowPadding = {26, 20};
    style.FramePadding = {10, 5};
    style.ItemSpacing = {10, 8};
    style.ItemInnerSpacing = {8, 6};
    style.ScrollbarSize = 12;
    style.GrabMinSize = 14;
    style.WindowBorderSize = 0;
    style.ChildBorderSize = 1;
    style.PopupBorderSize = 1;
    style.FrameBorderSize = 1;
    style.WindowRounding = 0;
    style.ChildRounding = 0;
    style.FrameRounding = 2;
    style.PopupRounding = 0;
    style.GrabRounding = 2;
    style.TabRounding = 0;
    style.ScrollbarRounding = 2;
    auto* c = style.Colors;
    c[ImGuiCol_Text] = Color(223, 228, 255);
    c[ImGuiCol_TextDisabled] = Color(110, 118, 155);
    c[ImGuiCol_WindowBg] = Color(8, 10, 24, 250);
    c[ImGuiCol_ChildBg] = Color(5, 6, 16, 205);
    c[ImGuiCol_PopupBg] = Color(10, 11, 28, 252);
    c[ImGuiCol_Border] = Color(60, 76, 160);
    c[ImGuiCol_BorderShadow] = Color(0, 0, 0, 0);
    c[ImGuiCol_FrameBg] = Color(18, 23, 56);
    c[ImGuiCol_FrameBgHovered] = Color(92, 18, 40);
    c[ImGuiCol_FrameBgActive] = Color(142, 21, 38);
    c[ImGuiCol_TitleBg] = Color(24, 30, 72);
    c[ImGuiCol_TitleBgActive] = Color(39, 53, 122);
    c[ImGuiCol_Button] = Color(24, 31, 76);
    c[ImGuiCol_ButtonHovered] = Color(160, 32, 44);
    c[ImGuiCol_ButtonActive] = Color(214, 82, 36);
    c[ImGuiCol_CheckMark] = Color(255, 178, 62);
    c[ImGuiCol_SliderGrab] = Color(111, 134, 232);
    c[ImGuiCol_SliderGrabActive] = Color(255, 178, 62);
    c[ImGuiCol_Header] = Color(142, 21, 38, 190);
    c[ImGuiCol_HeaderHovered] = Color(160, 32, 44, 220);
    c[ImGuiCol_HeaderActive] = Color(190, 50, 40);
    c[ImGuiCol_Separator] = Color(60, 76, 160, 200);
    c[ImGuiCol_Tab] = Color(18, 23, 56);
    c[ImGuiCol_TabHovered] = Color(160, 32, 44);
    c[ImGuiCol_TabSelected] = Color(142, 21, 38);
    c[ImGuiCol_TabSelectedOverline] = Color(111, 134, 232);
    c[ImGuiCol_ScrollbarBg] = Color(5, 6, 16, 160);
    c[ImGuiCol_ScrollbarGrab] = Color(39, 53, 122);
    c[ImGuiCol_ScrollbarGrabHovered] = Color(111, 134, 232);
    c[ImGuiCol_ScrollbarGrabActive] = Color(255, 178, 62);
    c[ImGuiCol_ResizeGrip] = Color(111, 134, 232, 60);
    c[ImGuiCol_ResizeGripHovered] = Color(255, 106, 42, 180);
    c[ImGuiCol_ResizeGripActive] = Color(255, 178, 62);
    c[ImGuiCol_ModalWindowDimBg] = Color(0, 0, 0, 150);
}

// Background, clock dial, stars and spiked frame of the settings window.
inline void Backdrop(ImDrawList* draw, ImVec2 pos, ImVec2 size, float scale) {
    const ImVec2 end{pos.x + size.x, pos.y + size.y};
    draw->PushClipRect(pos, end, false);
    draw->AddRectFilled(pos, end, IM_COL32(2, 3, 9, 252));
    // Soft blue glow behind the page.
    const ImVec2 centre{pos.x + size.x * .62f, pos.y + size.y * .48f};
    const float radius = std::max(size.x, size.y) * .62f;
    constexpr int segments = 48;
    const ImVec2 white = ImGui::GetFontTexUvWhitePixel();
    draw->PrimReserve(segments * 3, segments + 1);
    const unsigned base = draw->_VtxCurrentIdx;
    draw->PrimWriteVtx(centre, white, IM_COL32(25, 31, 68, 255));
    for (int i = 0; i < segments; ++i) {
        const float a = 6.2831853f * i / segments;
        draw->PrimWriteVtx({centre.x + std::cos(a) * radius, centre.y + std::sin(a) * radius},
                           white, IM_COL32(2, 3, 9, 0));
    }
    for (int i = 0; i < segments; ++i) {
        draw->PrimWriteIdx(ImDrawIdx(base));
        draw->PrimWriteIdx(ImDrawIdx(base + 1 + i));
        draw->PrimWriteIdx(ImDrawIdx(base + 1 + (i + 1) % segments));
    }
    unsigned seed = 41;
    const auto random = [&seed] {
        seed = seed * 1103515245u + 12345u;
        return (seed >> 16) & 0x7fff;
    };
    for (int i = 0; i < 90; ++i) {
        const ImVec2 star{pos.x + size.x * (random() % 1000) / 1000.f,
                          pos.y + size.y * .65f * (random() % 1000) / 1000.f};
        const float r = (random() % 3 == 0 ? 1.4f : .9f) * scale;
        draw->AddCircleFilled(star, r, IM_COL32(223, 228, 255, 50 + int(random() % 70)), 6);
    }
    // Faint clock face.
    const ImVec2 dial{pos.x + size.x * .64f, pos.y + size.y * .52f};
    const float s = std::min(size.x / 850.f, size.y / 680.f);
    const ImU32 faint = IM_COL32(111, 134, 232, 30);
    for (const auto& [r, width] : {std::pair{300.f, 2.f}, std::pair{284.f, 1.f},
                                   std::pair{220.f, 1.f}, std::pair{212.f, 3.f},
                                   std::pair{120.f, 1.f}})
        draw->AddCircle(dial, r * s, faint, 96, width * s);
    const auto at = [&](float r, float degrees) {
        const float a = (degrees - 90.f) * 3.14159265f / 180.f;
        return ImVec2{dial.x + std::cos(a) * r * s, dial.y + std::sin(a) * r * s};
    };
    for (int i = 0; i < 72; ++i)
        draw->AddLine(at(284, i * 5.f), at(i % 6 ? 273.f : 258.f, i * 5.f), faint, s);
    static constexpr const char* numerals[] = {"XII", "I",   "II",   "III", "IV", "V",
                                               "VI",  "VII", "VIII", "IX",  "X",  "XI"};
    ImFont* font = ImGui::GetFont();
    for (int i = 0; i < 12; ++i) {
        const ImVec2 point = at(240, i * 30.f);
        const float height = 28.f * s;
        const ImVec2 extent = font->CalcTextSizeA(height, FLT_MAX, 0, numerals[i]);
        draw->AddText(font, height, {point.x - extent.x / 2, point.y - extent.y / 2},
                      IM_COL32(111, 134, 232, 48), numerals[i]);
    }
    // Spikes along the top and bottom edge, then the frame.
    const float margin = 8.f * scale, tooth = 22.f * scale;
    int index = 0;
    for (float x = pos.x + margin; x + tooth <= end.x - margin; x += tooth, ++index) {
        const float length = (index % 6 == 0 ? 14.f : 8.f) * scale;
        draw->AddTriangleFilled({x, pos.y + margin}, {x + tooth, pos.y + margin},
                                {x + tooth / 2, pos.y + margin + length}, Frame);
        draw->AddTriangleFilled({x, end.y - margin}, {x + tooth / 2, end.y - margin - length},
                                {x + tooth, end.y - margin}, Frame);
    }
    draw->AddRect({pos.x + margin - scale, pos.y + margin - scale},
                  {end.x - margin + scale, end.y - margin + scale}, Frame, 0, 0, 3.f * scale);
    draw->PopClipRect();
}

inline void Crescent(ImDrawList* draw, ImVec2 c, float r, float direction) {
    // Outer half circle plus a flatter inner curve, split into convex slices.
    constexpr int steps = 16;
    ImVec2 outer[steps + 1], inner[steps + 1];
    for (int i = 0; i <= steps; ++i) {
        const float a = -1.5707963f + 3.14159265f * i / steps;
        outer[i] = {c.x + direction * std::cos(a) * r, c.y + std::sin(a) * r};
        inner[i] = {c.x + direction * std::cos(a) * r * .35f, c.y + std::sin(a) * r};
    }
    // Without edge smoothing the slices meet without visible seams.
    const ImDrawListFlags flags = draw->Flags;
    draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;
    for (int i = 0; i < steps; ++i)
        draw->AddQuadFilled(outer[i], outer[i + 1], inner[i + 1], inner[i], Accent);
    draw->Flags = flags;
    draw->AddBezierCubic(outer[0], {c.x + direction * r * 1.33f, c.y - r},
                         {c.x + direction * r * 1.33f, c.y + r}, outer[steps], Accent, 1.f);
}

// Centred heading with crescents and thorn vines.
inline void Title(const char* text, ImFont* font, float scale) {
    auto* draw = ImGui::GetWindowDrawList();
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    ImGui::PushFont(font);
    const ImVec2 extent = ImGui::CalcTextSize(text);
    const float centre = start.x + width / 2, middle = start.y + extent.y / 2 + 2 * scale;
    const ImVec2 at{centre - extent.x / 2, middle - extent.y / 2};
    draw->AddText({at.x, at.y + 2 * scale}, IM_COL32(0, 0, 0, 255), text);
    draw->AddText(at, TextColor, text);
    ImGui::PopFont();
    for (const float side : {-1.f, 1.f}) {
        const float moon = centre + side * (extent.x / 2 + 28 * scale);
        Crescent(draw, {moon, middle}, 12 * scale, -side);
        const float inner = moon + side * 20 * scale;
        const float outer = side < 0 ? start.x : start.x + width;
        if (side * (outer - inner) < 60 * scale)
            continue;
        const auto x = [&](float t) { return inner + (outer - inner) * t; };
        draw->AddBezierCubic({x(0), middle - 4 * scale}, {x(.12f), middle - 18 * scale},
                             {x(.18f), middle + 14 * scale}, {x(.34f), middle}, Accent,
                             1.6f * scale);
        draw->AddLine({x(.34f), middle}, {x(.97f), middle}, Accent, 1.6f * scale);
        for (const float t : {.45f, .62f, .79f}) {
            draw->AddLine({x(t), middle}, {x(t + .05f), middle - 8 * scale}, Accent, scale);
            draw->AddLine({x(t + .05f), middle - 8 * scale}, {x(t + .07f), middle}, Accent, scale);
        }
    }
    ImGui::Dummy({width, extent.y + 8 * scale});
}

// Entry of the page list on the left.
inline bool NavItem(const char* label, bool selected, float scale) {
    const ImVec2 size{ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() + 16 * scale};
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton(label, size, ImGuiButtonFlags_EnableNav);
    const bool hovered = ImGui::IsItemHovered() || ImGui::IsItemFocused();
    auto* draw = ImGui::GetWindowDrawList();
    const ImVec2 end{pos.x + size.x, pos.y + size.y};
    if (selected || hovered) {
        const ImU32 left = ImGui::GetColorU32(selected ? Red : IM_COL32(142, 21, 38, 140));
        const ImU32 right = ImGui::GetColorU32(IM_COL32(142, 21, 38, 0));
        draw->AddRectFilledMultiColor(pos, end, left, right, right, left);
    }
    if (selected)
        draw->AddRectFilled(pos, {pos.x + 3 * scale, end.y}, Accent);
    else
        draw->AddLine({pos.x, end.y}, end, IM_COL32(111, 134, 232, 55), scale);
    draw->AddText({pos.x + 16 * scale, pos.y + (size.y - ImGui::GetFontSize()) / 2},
                  ImGui::GetColorU32(selected || hovered ? Gold : Dim), label);
    return clicked;
}

// Pointed button used for the main actions; glows red-orange under the pointer.
inline bool HexButton(const char* label, ImVec2 size, bool primary, float scale) {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton(label, size, ImGuiButtonFlags_EnableNav);
    const bool hovered = ImGui::IsItemHovered() || ImGui::IsItemFocused();
    auto* draw = ImGui::GetWindowDrawList();
    const float cut = std::min(12.f * scale, size.y / 2);
    const ImVec2 points[6]{{pos.x, pos.y + size.y / 2},
                           {pos.x + cut, pos.y},
                           {pos.x + size.x - cut, pos.y},
                           {pos.x + size.x, pos.y + size.y / 2},
                           {pos.x + size.x - cut, pos.y + size.y},
                           {pos.x + cut, pos.y + size.y}};
    const ImU32 fill = hovered   ? IM_COL32(160, 28, 40, 255)
                       : primary ? IM_COL32(100, 14, 32, 255)
                                 : IM_COL32(17, 22, 54, 255);
    draw->AddConvexPolyFilled(points, 6, ImGui::GetColorU32(fill));
    if (hovered)
        draw->AddPolyline(points, 6, ImGui::GetColorU32(IM_COL32(255, 106, 42, 90)),
                          ImDrawFlags_Closed, 6.f * scale);
    draw->AddPolyline(points, 6,
                      ImGui::GetColorU32(hovered ? IM_COL32(255, 106, 42, 255) : Accent),
                      ImDrawFlags_Closed, 1.6f * scale);
    const char* hidden = std::strstr(label, "##");
    const char* shown = hidden ? hidden : label + std::strlen(label);
    const ImVec2 extent = ImGui::CalcTextSize(label, shown);
    draw->AddText({pos.x + (size.x - extent.x) / 2, pos.y + (size.y - extent.y) / 2},
                  ImGui::GetColorU32(hovered ? Gold : TextColor), label, shown);
    return clicked;
}

} // namespace MM3D::Theme
