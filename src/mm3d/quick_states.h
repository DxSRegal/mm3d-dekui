// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <atomic>

// Hand-off between the F1 menu and the emulation thread for emulator save states.
namespace MM3D::QuickStates {
constexpr int Slots = 3;
inline std::atomic<int> request{0};            // n saves slot n, -n loads slot n.
inline std::array<std::atomic<long long>, Slots> saved_at{}; // Unix seconds, 0 = empty.
inline std::array<std::atomic<bool>, Slots> loadable{};      // Made by this exact build.
} // namespace MM3D::QuickStates
