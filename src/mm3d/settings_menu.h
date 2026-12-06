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
// Controller input for the menu, and what happened in it (for its sounds).
enum class MenuKey { Up, Down, Left, Right, Accept, Cancel, Previous, Next };
enum MenuEvent : unsigned { MenuMoved = 1, MenuSelected = 2, MenuBack = 4 };
// The in-game settings menu, usable while no game is running. Feed input through the
// functions in diagnostics.h. Only one instance may exist, and never next to a game.
class SettingsMenu {
public:
    SettingsMenu();
    ~SettingsMenu();
    // Fills width*height premultiplied ARGB pixels. Returns false once the player closed it.
    bool Render(std::uint32_t* pixels, int width, int height);
    // Returns false if this input asks to close the menu.
    bool Gamepad(MenuKey key, bool down);
    unsigned TakeEvents();
    // Opens on the Mods page instead of the first one.
    void ShowMods();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace MM3D
