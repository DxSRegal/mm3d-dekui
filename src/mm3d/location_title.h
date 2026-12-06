// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <cstdint>
#include "mm3d/discord_area.h"
#include "mm3d/simple_cheats.h"

// Reads the scene the player is in so the overlay can show its German name in a corner
// when a new area is entered. Read only.
namespace MM3D::LocationTitle {
inline std::atomic<bool> enabled{true};
inline std::atomic<int> scene{-1};                 // the area to show, -1 for none
inline std::atomic<std::uint32_t> generation{0};  // grows with every area that was entered
inline int last_scene{-1};                         // only touched by the emulation thread

inline void Reset() {
    last_scene = -1;
    scene.store(-1);
}

// Scenes whose name is only a placeholder or a transition are not announced.
inline bool Announced(int scene_id) {
    if (scene_id < 0 || scene_id > 0x74 || scene_id == 0x08)
        return false;
    const std::string area = DiscordArea::Describe(scene_id).area;
    return area != "Irgendwo in Termina";
}

template <class M>
void Tick(M& m, bool supported_title) {
    int now = -1;
    if (enabled && supported_title && SimpleCheats::CodeMatches(m) && SimpleCheats::InGame(m)) {
        if (const auto context = m.Read(0x72f5c0)) {
            if (const auto game = m.Read(*context + 0x16c)) {
                if (const auto value = SimpleCheats::Get(m, *game + 0x148, 2))
                    now = static_cast<int>(*value);
            }
        }
    }
    if (now < 0) {
        last_scene = -1; // After the main menu or a loaded save the first area is announced again.
        return;
    }
    if (now == last_scene)
        return;
    last_scene = now;
    if (Announced(now)) {
        scene.store(now);
        generation.fetch_add(1);
    }
}
} // namespace MM3D::LocationTitle
