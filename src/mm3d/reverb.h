// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace MM3D {
// Adds a short hall to interleaved stereo audio (four combs and two allpasses per
// side). The result is longer than the input so the tail can ring out.
struct Hall {
    float wet{.45f};
    double decay{1.4}; // seconds until the echo has died away
    double tail{1.5};  // longest extra length in seconds
};
// For sounds that repeat quickly, so that they do not turn muddy.
inline constexpr Hall LightHall{.22f, .6, .6};

inline std::vector<float> Reverb(const std::vector<float>& input, int rate, Hall hall = {}) {
    if (input.size() < 2 || rate <= 0)
        return input;
    const std::size_t frames = input.size() / 2;
    const std::size_t total = frames + std::size_t(rate * hall.tail);
    std::vector<float> output(total * 2, 0.f);
    static constexpr std::array<double, 4> combs{.0297, .0371, .0411, .0437};
    static constexpr std::array<double, 2> passes{.0050, .0017};
    for (int side = 0; side < 2; ++side) {
        const auto dry = [&](std::size_t n) { return n < frames ? input[n * 2 + side] : 0.f; };
        std::vector<float> wet(total, 0.f);
        for (const double seconds : combs) {
            // Slightly different delays left and right widen the hall.
            std::vector<float> line(std::max<std::size_t>(1, std::size_t((seconds + side * .0007) * rate)));
            float damped = 0.f;
            const float feedback = float(std::pow(.001, seconds / hall.decay));
            for (std::size_t n = 0, at = 0; n < total; ++n, at = (at + 1) % line.size()) {
                const float echo = line[at];
                damped = echo * .75f + damped * .25f;
                line[at] = dry(n) + damped * feedback;
                wet[n] += echo * .25f;
            }
        }
        for (const double seconds : passes) {
            std::vector<float> line(std::max<std::size_t>(1, std::size_t(seconds * rate)));
            for (std::size_t n = 0, at = 0; n < total; ++n, at = (at + 1) % line.size()) {
                const float delayed = line[at];
                const float value = wet[n] + delayed * .5f;
                line[at] = value;
                wet[n] = delayed - value * .5f;
            }
        }
        for (std::size_t n = 0; n < total; ++n)
            output[n * 2 + side] = std::clamp(dry(n) * .9f + wet[n] * hall.wet, -1.f, 1.f);
    }
    // Drop the inaudible end, then fade the last moment to avoid a click.
    std::size_t end = total;
    while (end > frames && std::abs(output[(end - 1) * 2]) < .002f &&
           std::abs(output[(end - 1) * 2 + 1]) < .002f)
        --end;
    output.resize(end * 2);
    const std::size_t fade = std::min<std::size_t>(end, std::size_t(rate) / 50);
    for (std::size_t n = 0; n < fade; ++n)
        for (int side = 0; side < 2; ++side)
            output[(end - 1 - n) * 2 + side] *= float(n) / float(fade);
    return output;
}
} // namespace MM3D
