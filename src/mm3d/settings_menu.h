// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <cstdint>
#include <memory>

namespace MM3D {
// True while this menu exists; the window then keeps Escape for it.
inline std::atomic<bool> menu_without_game{false};
// Reads the saved Discord choices before any menu or game has loaded them.
void LoadDiscordPreferences();
// The in-game settings menu, usable while no game is running. Feed input through the
// functions in diagnostics.h. Only one instance may exist, and never next to a game.
class SettingsMenu {
public:
    SettingsMenu();
    ~SettingsMenu();
    // Fills width*height premultiplied ARGB pixels. Returns false once the player closed it.
    bool Render(std::uint32_t* pixels, int width, int height);

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace MM3D
