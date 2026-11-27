/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79: src/misc/lv_math.h and lv_math.c. */
/*
 * MIT licence
 * Copyright (c) 2025 LVGL Kft
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the “Software”), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

#include "math.hpp"

namespace lacon {

static const uint16_t sin0_90_table[] = {
    0,
    572,
    1144,
    1715,
    2286,
    2856,
    3425,
    3993,
    4560,
    5126,
    5690,
    6252,
    6813,
    7371,
    7927,
    8481,
    9032,
    9580,
    10126,
    10668,
    11207,
    11743,
    12275,
    12803,
    13328,
    13848,
    14365,
    14876,
    15384,
    15886,
    16384,
    16877,
    17364,
    17847,
    18324,
    18795,
    19261,
    19720,
    20174,
    20622,
    21063,
    21498,
    21926,
    22348,
    22763,
    23170,
    23571,
    23965,
    24351,
    24730,
    25102,
    25466,
    25822,
    26170,
    26510,
    26842,
    27166,
    27482,
    27789,
    28088,
    28378,
    28660,
    28932,
    29197,
    29452,
    29698,
    29935,
    30163,
    30382,
    30592,
    30792,
    30983,
    31164,
    31336,
    31499,
    31651,
    31795,
    31928,
    32052,
    32166,
    32270,
    32365,
    32449,
    32524,
    32588,
    32643,
    32688,
    32723,
    32748,
    32763,
    32768
};

int32_t sin_degrees(int32_t angle) noexcept {
    angle %= 360;
    if (angle < 0) {
        angle += 360;
    }

    if (angle < 90) {
        return sin0_90_table[angle];
    }

    if (angle < 180) {
        return sin0_90_table[180 - angle];
    }

    if (angle < 270) {
        return -sin0_90_table[angle - 180];
    }

    return -sin0_90_table[360 - angle];
}

int32_t cos_degrees(int32_t angle) noexcept {
    return sin_degrees(angle % 360 + 90);
}

SqrtResult sqrt(uint32_t value) noexcept {
    // Same bit-trial algorithm and precision as lv_sqrt. Widen the scaled
    // operand and square to support the entire uint32_t domain without overflow.
    const uint64_t scaled = uint64_t(value) << 8;
    uint32_t       root = 0;
    uint32_t       mask = 1U << 19;

    do {
        const uint32_t trial = root + mask;

        if (uint64_t(trial) * trial <= scaled) {
            root = trial;
        }
        mask >>= 1;
    } while (mask);

    return { static_cast<uint16_t>(root >> 4), static_cast<uint16_t>((root & 0xf) << 4) };
}

int32_t map(int32_t value, int32_t in_min, int32_t in_max, int32_t out_min, int32_t out_max) noexcept {
    if (in_max == in_min) {
        return out_min;
    }

    if ((in_max > in_min && value >= in_max) || (in_max < in_min && value <= in_max)) {
        return out_max;
    }

    if ((in_max > in_min && value <= in_min) || (in_max < in_min && value >= in_min)) {
        return out_min;
    }

    // LVGL's linear mapping and truncation, with unsigned magnitudes so even
    // the product of two full int32_t ranges fits in uint64_t.
    const int64_t  delta_in = int64_t(in_max) - in_min;
    const int64_t  delta_out = int64_t(out_max) - out_min;
    const uint64_t distance = delta_in > 0 ? int64_t(value) - in_min : int64_t(in_min) - value;
    const uint64_t input_range = delta_in > 0 ? delta_in : -delta_in;
    const uint64_t output_range = delta_out >= 0 ? delta_out : -delta_out;
    const int64_t  offset = static_cast<int64_t>(distance * output_range / input_range);

    return static_cast<int32_t>(int64_t(out_min) + (delta_out >= 0 ? offset : -offset));
}

} // namespace lacon
