// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <mutex>
#include <string>
namespace MM3D::PlayerSettings {
// Render thread requests; the frontend applies/saves through its settings API.
inline std::atomic<int> resolution{4}, volume{100}, vsync{1}, cache{1};
inline std::atomic<int> set_resolution{-1}, set_volume{-1}, set_vsync{-1}, set_cache{-1};
inline std::atomic<int> hardware_shaders{0}, set_hardware_shaders{-1};
inline std::atomic<int> async_shaders{0}, set_async_shaders{-1};
inline std::atomic<int> textures{0}, set_textures{-1};
inline std::atomic<bool> open_textures{false};
inline std::atomic<bool> open_cheats{false};
inline std::atomic<bool> open_mods{false};
inline std::atomic<bool> export_file_list{false}; // Info page: save the game's file names
// Map the connected controller again, replacing the automatic profile.
inline std::atomic<bool> reset_controller{false};
inline std::atomic<int> reset_controller_status{0}; // 0 idle, 1 mapped, 2 no controller.
// Frontend signals after the shader/loading screen has faded away.
inline std::atomic<bool> startup_hint_requested{false};
// Native CFG language IDs; requests are applied on the emulation thread.
inline std::atomic<int> game_language{1}, set_game_language{-1};
inline std::atomic<int> game_language_status{0}; // 0 idle, 1 pending, 2 saved, 3 failed
inline constexpr bool SupportedLanguage(int value){return value>=1&&value<=5;}
inline std::atomic<bool> fullscreen_shortcut{false}, textures_shortcut{false}, pause_shortcut{false};
// The keys the frontend currently uses, shown in the key list of the settings.
inline std::mutex shortcut_text_mutex;
inline std::string pause_key_text{"F3"}, fullscreen_key_text{"F11"};
inline std::string ShortcutText(const std::string& from){std::lock_guard lock(shortcut_text_mutex);return from;}
inline void SetShortcutText(std::string& to,const std::string& text){std::lock_guard lock(shortcut_text_mutex);to=text;}
inline std::atomic<bool> controls{false}, fullscreen{false}, quit{false}, about{false}, pause_toggle{false};
// F10 and holding Escape: the frontend acts, the overlay shows what is happening.
inline std::atomic<bool> mute_toggle{false}, escape_down{false}, escape_pressed{false};
inline std::atomic<int> mute_notice{0}; // 1 muted, 2 unmuted.
inline std::atomic<float> exit_hold{0.f}; // Progress of the hold, 0..1.
inline std::atomic<bool> exit_quits{false}; // The running hold closes Dekui (Shift + Esc).
inline std::atomic<bool> quit_down{false};  // Shift + Esc is held.
}
