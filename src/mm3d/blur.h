// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace MM3D {

// Running-sum box blur over one row or column. Everything outside the image counts as empty.
inline void BoxBlurLine(const float* in, float* out, int n, int stride, int radius) {
    const float norm = 1.f / float(2 * radius + 1);
    float sum = 0;
    for (int i = 0; i <= radius && i < n; ++i)
        sum += in[std::ptrdiff_t(i) * stride];
    for (int i = 0; i < n; ++i) {
        out[std::ptrdiff_t(i) * stride] = sum * norm;
        const int add = i + radius + 1, drop = i - radius;
        if (add < n)
            sum += in[std::ptrdiff_t(add) * stride];
        if (drop >= 0)
            sum -= in[std::ptrdiff_t(drop) * stride];
    }
}

// Blurs a w*h image of values in place. Three box passes in each direction come very close to
// a Gaussian with the given sigma, and the cost does not grow with the radius.
inline void GaussianBlur(std::vector<float>& values, int w, int h, float sigma) {
    if (w <= 0 || h <= 0 || sigma < 0.5f)
        return;
    const int radius = std::max(1, int(std::lround(sigma)));
    std::vector<float> scratch(values.size());
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < h; ++y)
            BoxBlurLine(&values[std::size_t(y) * w], &scratch[std::size_t(y) * w], w, 1, radius);
        for (int x = 0; x < w; ++x)
            BoxBlurLine(&scratch[x], &values[x], h, w, radius);
    }
}

} // namespace MM3D
