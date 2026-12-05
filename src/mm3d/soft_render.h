// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <imgui.h>

// Draws Dear ImGui output on the CPU, so the settings menu also works before a game (and
// therefore a Vulkan renderer) exists. Target pixels are premultiplied 0xAARRGGBB.
namespace MM3D::SoftRender {

struct Texture {
    const unsigned char* rgba{};
    int width{}, height{};
};

inline void Blend(std::uint32_t& target, float r, float g, float b, float a) {
    // Integer mixing; large translucent areas are the expensive part of the menu.
    const auto whole = [](float v) { return std::uint32_t(std::min(v, 255.f) + .5f); };
    if (a < .5f)
        return;
    const std::uint32_t alpha = whole(a), keep = 255 - alpha;
    const std::uint32_t source_rb = (whole(r) << 16) | whole(b);
    const std::uint32_t source_ag = (255u << 16) | whole(g);
    const auto mix = [&](std::uint32_t source, std::uint32_t old) {
        const std::uint32_t t = source * alpha + old * keep + 0x00800080u;
        return ((t + ((t >> 8) & 0x00ff00ffu)) >> 8) & 0x00ff00ffu;
    };
    target = mix(source_rb, target & 0x00ff00ffu) |
             (mix(source_ag, (target >> 8) & 0x00ff00ffu) << 8);
}

inline void Triangle(std::uint32_t* pixels, int width, int height, const ImVec4& clip,
                     const Texture& texture, const ImDrawVert& v0, ImDrawVert v1, ImDrawVert v2) {
    const auto edge = [](const ImVec2& a, const ImVec2& b, float x, float y) {
        return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
    };
    float area = edge(v0.pos, v1.pos, v2.pos.x, v2.pos.y);
    if (area == 0.f)
        return;
    if (area < 0.f) {
        std::swap(v1, v2);
        area = -area;
    }
    const int x0 = std::max({0, int(std::floor(clip.x)),
                             int(std::floor(std::min({v0.pos.x, v1.pos.x, v2.pos.x})))});
    const int y0 = std::max({0, int(std::floor(clip.y)),
                             int(std::floor(std::min({v0.pos.y, v1.pos.y, v2.pos.y})))});
    const int x1 = std::min({width, int(std::ceil(clip.z)),
                             int(std::ceil(std::max({v0.pos.x, v1.pos.x, v2.pos.x})))});
    const int y1 = std::min({height, int(std::ceil(clip.w)),
                             int(std::ceil(std::max({v0.pos.y, v1.pos.y, v2.pos.y})))});
    if (x0 >= x1 || y0 >= y1)
        return;
    // A pixel exactly on a shared edge belongs to one of the two triangles only.
    const auto owns = [](const ImVec2& a, const ImVec2& b) {
        return (a.y == b.y && b.x > a.x) || b.y < a.y;
    };
    const bool own0 = owns(v1.pos, v2.pos), own1 = owns(v2.pos, v0.pos),
               own2 = owns(v0.pos, v1.pos);
    const bool flat_uv = v0.uv.x == v1.uv.x && v0.uv.y == v1.uv.y && v0.uv.x == v2.uv.x &&
                         v0.uv.y == v2.uv.y;
    const auto channel = [](ImU32 color, int shift) { return float((color >> shift) & 255); };
    const auto sample = [&](float u, float v, float* out) {
        // Bilinear, because text is scaled by the settings size.
        const float fx = std::clamp(u * texture.width - .5f, 0.f, float(texture.width - 1));
        const float fy = std::clamp(v * texture.height - .5f, 0.f, float(texture.height - 1));
        const int ix = int(fx), iy = int(fy);
        const int jx = std::min(ix + 1, texture.width - 1), jy = std::min(iy + 1, texture.height - 1);
        const float tx = fx - ix, ty = fy - iy;
        for (int c = 0; c < 4; ++c) {
            const auto at = [&](int x, int y) {
                return float(texture.rgba[(size_t(y) * texture.width + x) * 4 + c]);
            };
            const float top = at(ix, iy) + (at(jx, iy) - at(ix, iy)) * tx;
            const float bottom = at(ix, jy) + (at(jx, jy) - at(ix, jy)) * tx;
            out[c] = (top + (bottom - top) * ty) / 255.f;
        }
    };
    float texel[4]{1, 1, 1, 1};
    if (flat_uv)
        sample(v0.uv.x, v0.uv.y, texel);
    const float inverse = 1.f / area;
    const bool flat = flat_uv && v0.col == v1.col && v0.col == v2.col;
    const float flat_r = channel(v0.col, IM_COL32_R_SHIFT) * texel[0];
    const float flat_g = channel(v0.col, IM_COL32_G_SHIFT) * texel[1];
    const float flat_b = channel(v0.col, IM_COL32_B_SHIFT) * texel[2];
    const float flat_a = channel(v0.col, IM_COL32_A_SHIFT) * texel[3];
    const bool opaque = flat && flat_a >= 254.5f;
    const std::uint32_t solid = 0xff000000u | (std::uint32_t(flat_r + .5f) << 16) |
                                (std::uint32_t(flat_g + .5f) << 8) | std::uint32_t(flat_b + .5f);
    const ImVec2 corners[3][2]{{v1.pos, v2.pos}, {v2.pos, v0.pos}, {v0.pos, v1.pos}};
    for (int y = y0; y < y1; ++y) {
        const float py = y + .5f;
        std::uint32_t* row = pixels + size_t(y) * width;
        // Narrow the row to the part between the three edges before testing pixels.
        float low = float(x0), high = float(x1);
        for (const auto& side : corners) {
            const float slope = -(side[1].y - side[0].y);
            const float offset = edge(side[0], side[1], 0.f, py);
            if (slope > 0)
                low = std::max(low, -offset / slope - 1.5f);
            else if (slope < 0)
                high = std::min(high, -offset / slope + 1.5f);
        }
        const int from = std::max(x0, int(std::max(low, 0.f)));
        const int to = std::min(x1, int(std::max(high, 0.f)) + 1);
        for (int x = from; x < to; ++x) {
            const float px = x + .5f;
            const float w0 = edge(v1.pos, v2.pos, px, py);
            const float w1 = edge(v2.pos, v0.pos, px, py);
            const float w2 = edge(v0.pos, v1.pos, px, py);
            if (w0 < 0 || w1 < 0 || w2 < 0 || (w0 == 0 && !own0) || (w1 == 0 && !own1) ||
                (w2 == 0 && !own2))
                continue;
            if (opaque) {
                row[x] = solid;
                continue;
            }
            if (flat) {
                Blend(row[x], flat_r, flat_g, flat_b, flat_a);
                continue;
            }
            const float a = w0 * inverse, b = w1 * inverse, c = w2 * inverse;
            if (!flat_uv)
                sample(a * v0.uv.x + b * v1.uv.x + c * v2.uv.x,
                       a * v0.uv.y + b * v1.uv.y + c * v2.uv.y, texel);
            if (texel[3] <= 0.f)
                continue;
            const auto mix = [&](int shift) {
                return a * channel(v0.col, shift) + b * channel(v1.col, shift) +
                       c * channel(v2.col, shift);
            };
            Blend(row[x], mix(IM_COL32_R_SHIFT) * texel[0], mix(IM_COL32_G_SHIFT) * texel[1],
                  mix(IM_COL32_B_SHIFT) * texel[2], mix(IM_COL32_A_SHIFT) * texel[3]);
        }
    }
}

// The only texture of the player settings menu is the font atlas.
inline void Render(const ImDrawData& data, const Texture& texture, std::uint32_t* pixels,
                   int width, int height) {
    for (const ImDrawList* list : data.CmdLists) {
        for (const ImDrawCmd& command : list->CmdBuffer) {
            if (command.UserCallback)
                continue;
            const ImVec4 clip{command.ClipRect.x - data.DisplayPos.x,
                              command.ClipRect.y - data.DisplayPos.y,
                              command.ClipRect.z - data.DisplayPos.x,
                              command.ClipRect.w - data.DisplayPos.y};
            for (unsigned i = 0; i + 2 < command.ElemCount; i += 3) {
                const auto vertex = [&](unsigned k) {
                    ImDrawVert v = list->VtxBuffer[command.VtxOffset +
                                                   list->IdxBuffer[command.IdxOffset + i + k]];
                    v.pos.x -= data.DisplayPos.x;
                    v.pos.y -= data.DisplayPos.y;
                    return v;
                };
                Triangle(pixels, width, height, clip, texture, vertex(0), vertex(1), vertex(2));
            }
        }
    }
}

} // namespace MM3D::SoftRender
