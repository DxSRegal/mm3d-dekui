// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <chrono>
#include <optional>
#include <string>
#include <discord_rpc.h>
#include "common/logging/log.h"
#include "core/core.h"
#include "core/hle/service/hid/hid.h"
#include "core/memory.h"
#include "mm3d/discord_area.h"

namespace MM3D {
// Owned and ticked by the emulation thread, so guest memory is read between CPU slices.
class DiscordPresence {
public:
    ~DiscordPresence() { Stop(); }

    void Tick(Core::System& system) {
        const auto now = std::chrono::steady_clock::now();
        // Watch the game state even while disabled; short title transitions matter.
        if (now - last_poll >= std::chrono::milliseconds(10)) {
            last_poll = now;
            Poll(system);
        }
        if (!DiscordArea::enabled.load()) {
            Stop();
            return;
        }
        const bool area = DiscordArea::show_area.load();
        if (active && now - last_check < std::chrono::seconds(5))
            return;
        last_check = now;
        if (!active) {
            DiscordEventHandlers handlers{};
            Discord_Initialize("1578857474952397030", &handlers, 0, nullptr);
            started = std::chrono::duration_cast<std::chrono::seconds>(
                          std::chrono::system_clock::now().time_since_epoch())
                          .count();
            active = true;
            last_shown.clear();
        }
        const int scene = area ? current : DiscordArea::Menu;
        const auto text = DiscordArea::Describe(scene);
        std::string details = area ? text.activity : "Rettet Termina";
        std::string state = area ? text.area : "";
        // Hearts and rupees only mean something once a save is being played.
        if (DiscordArea::show_stats.load() && current != DiscordArea::Menu && !stats.empty())
            state += (state.empty() ? "" : " · ") + stats;
        if (away)
            details = "AFK – macht gerade Pause";

        const std::string shown = details + '\n' + state;
        if (shown == last_shown)
            return;
        last_shown = shown;
        DiscordRichPresence presence{};
        presence.details = details.c_str();
        presence.state = state.empty() ? nullptr : state.c_str();
        presence.largeImageKey = "logo";
        presence.largeImageText = "Dekui";
        presence.startTimestamp = started;
        Discord_UpdatePresence(&presence);
    }

private:
    void Poll(Core::System& system) {
        struct Guest {
            Memory::MemorySystem& memory;
            std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
        } guest{system.Memory()};
        const auto state = DiscordArea::ReadState(guest);
        current = tracker.Update(state);
        stats = DiscordArea::ReadStats(guest);
        if (const auto hid = Service::HID::GetModule(system)) {
            const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(
                                     std::chrono::steady_clock::now().time_since_epoch())
                                     .count();
            away = idle.Update(hid->GetState().hex, seconds);
        }
        if (state.type != logged.type || state.scene != logged.scene) {
            logged = state;
            LOG_INFO(Frontend, "Discord area: state={} scene={} shown={}", state.type,
                     state.scene, current);
        }
    }

    void Stop() {
        if (!active)
            return;
        Discord_ClearPresence();
        Discord_Shutdown();
        active = false;
    }

    bool active = false, away = false;
    s64 started = 0;
    std::string last_shown, stats;
    DiscordArea::Idle idle;
    std::chrono::steady_clock::time_point last_check{}, last_poll{};
    DiscordArea::Tracker tracker;
    DiscordArea::State logged;
    int current = DiscordArea::Menu;
};
} // namespace MM3D
