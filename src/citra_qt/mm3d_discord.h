// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <chrono>
#include <optional>
#include <discord_rpc.h>
#include "core/core.h"
#include "core/memory.h"
#include "mm3d/discord_area.h"

namespace MM3D {
// Owned and ticked by the emulation thread, so guest memory is read between CPU slices.
class DiscordPresence {
public:
    ~DiscordPresence() { Stop(); }

    void Tick(Core::System& system) {
        if (!DiscordArea::enabled.load()) {
            Stop();
            return;
        }
        const bool area = DiscordArea::show_area.load();
        const auto now = std::chrono::steady_clock::now();
        if (active && area == last_area && now - last_check < std::chrono::seconds(5))
            return;
        last_check = now;
        if (!active) {
            DiscordEventHandlers handlers{};
            Discord_Initialize("1578857474952397030", &handlers, 0, nullptr);
            started = std::chrono::duration_cast<std::chrono::seconds>(
                          std::chrono::system_clock::now().time_since_epoch())
                          .count();
            active = true;
            last_scene.reset();
        }
        struct Guest {
            Memory::MemorySystem& memory;
            std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
        } guest{system.Memory()};
        const int scene = area ? DiscordArea::ReadScene(guest) : DiscordArea::Menu;
        if (last_scene == scene && area == last_area)
            return;
        last_scene = scene;
        last_area = area;

        const auto text = DiscordArea::Describe(scene);
        DiscordRichPresence presence{};
        presence.details = area ? text.activity : "Rettet Termina";
        presence.state = area ? text.area : nullptr;
        presence.largeImageKey = "logo";
        presence.largeImageText = "Dekui";
        presence.startTimestamp = started;
        Discord_UpdatePresence(&presence);
    }

private:
    void Stop() {
        if (!active)
            return;
        Discord_ClearPresence();
        Discord_Shutdown();
        active = false;
    }

    bool active = false, last_area = true;
    s64 started = 0;
    std::optional<int> last_scene;
    std::chrono::steady_clock::time_point last_check{};
};
} // namespace MM3D
