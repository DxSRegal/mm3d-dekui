// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <cstdint>
#include "mm3d/simple_cheats.h"

// Reads the Bombers' notebook password of the current cycle so the overlay can
// show it near the hideout. Read only.
namespace MM3D::BomberCode {
inline constexpr std::uint32_t Address = 0x776567; // five digits, 1..5 each
inline constexpr std::uint32_t EastClockTown = 0x6c;
inline std::atomic<bool> enabled{true};
inline std::atomic<int> shown{0}; // e.g. 24153; 0 hides the box

// Five different digits from 1 to 5, otherwise no code has been generated yet.
template <class M>
int Read(M& m) {
    int code = 0;
    unsigned seen = 0;
    for (std::uint32_t i = 0; i < 5; ++i) {
        const auto digit = SimpleCheats::Get(m, Address + i, 1);
        if (!digit || *digit < 1 || *digit > 5 || (seen & (1u << *digit)))
            return 0;
        seen |= 1u << *digit;
        code = code * 10 + static_cast<int>(*digit);
    }
    return code;
}

template <class M>
void Tick(M& m, bool supported_title) {
    int code = 0;
    if (enabled && supported_title && SimpleCheats::CodeMatches(m) && SimpleCheats::InGame(m)) {
        const auto context = m.Read(0x72f5c0), game = m.Read(*context + 0x16c);
        if (SimpleCheats::Get(m, *game + 0x148, 2) == EastClockTown)
            code = Read(m);
    }
    shown = code;
}
} // namespace MM3D::BomberCode
