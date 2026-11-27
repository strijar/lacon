// Adapted from LVGL src/misc/lv_math.h; provenance and MIT notice: math.cpp.
#ifndef LACON_CORE_MATH_HPP
#define LACON_CORE_MATH_HPP

#include <stdint.h>

namespace lacon {

constexpr int32_t min(int32_t a, int32_t b) noexcept {
    return a < b ? a : b;
}

constexpr int32_t max(int32_t a, int32_t b) noexcept {
    return a > b ? a : b;
}

// low <= high.
constexpr int32_t clamp(int32_t value, int32_t low, int32_t high) noexcept {
    return max(low, min(value, high));
}

// LV_UDIV255, exact floor(value / 255) for value in 0..65535.
constexpr uint32_t divide_255(uint32_t value) noexcept {
    return (value * 0x8081U) >> 23;
}

constexpr int32_t trigo_shift = 15;
constexpr int32_t trigo_one = 1 << trigo_shift;

// Integer degrees; result in -32768..32768, from the LVGL table.
int32_t sin_degrees(int32_t angle) noexcept;
int32_t cos_degrees(int32_t angle) noexcept;

struct SqrtResult {
    uint16_t integer;
    uint16_t fraction; // Units of 1/256; four significant fractional bits, as in LVGL.
};

SqrtResult sqrt(uint32_t value) noexcept;

// Clamps to endpoints, supports reversed ranges; equal inputs return out_min.
int32_t map(int32_t value, int32_t in_min, int32_t in_max, int32_t out_min, int32_t out_max) noexcept;

} // namespace lacon

#endif // LACON_CORE_MATH_HPP
