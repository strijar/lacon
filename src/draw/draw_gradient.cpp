/* Adapted from LVGL 9.5 e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/draw/sw/lv_draw_sw_grad.c (interpolation, extension, fixed-point scanlines),
 * src/misc/lv_math.c (lv_sqrt bit trials and lv_atan2 angle approximation).
 * Coefficients/intermediates widened; no global cache or heap-owned setup state. */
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

#include "draw_gradient_private.hpp"
#include "core/math.hpp"

namespace lacon {

namespace {

// LVGL lv_sqrt bit trials, integer-only and widened for radial determinants.
int64_t square_root(uint64_t value) noexcept {
    uint64_t root = 0;

    for (uint64_t bit = uint64_t(1) << 31; bit; bit >>= 1) {
        const uint64_t trial = root + bit;

        if (trial * trial <= value)
            root = trial;
    }
    return int64_t(root);
}

// LVGL lv_atan2; Roman Black's integer-degree approximation (January 2011).
// Arguments follow atan2(y,x). Caller handles the zero vector.
int32_t angle(int32_t y, int32_t x) noexcept {
    const uint32_t ux = uint32_t(x < 0 ? -x : x);
    const uint32_t uy = uint32_t(y < 0 ? -y : y);
    uint32_t       degree = uy > ux ? ux * 45 / uy : uy * 45 / ux;
    const uint32_t temp = degree;

    if (temp > 22) {
        degree += (temp <= 44) + (temp <= 41) + (temp <= 37) + (temp <= 32);
    } else {
        degree += (temp >= 2) + (temp >= 6) + (temp >= 10) + (temp >= 15);
    }

    if (uy > ux)
        degree = 90 - degree;

    if (x < 0)
        degree = y < 0 ? 180 + degree : 180 - degree;
    else if (y < 0)
        degree = 360 - degree;
    return int32_t(degree);
}

bool resolve(int32_t value, int32_t size, int32_t &result) noexcept {
    const int64_t pixel = is_percent(value) ? int64_t(percent_value(value)) * size / 100 : value;

    if (pixel < -16383 || pixel > 16383)
        return false;
    result = int32_t(pixel);
    return true;
}

bool resolve(Point point, Size size, Point &result) noexcept {
    return resolve(point.x, size.width, result.x) && resolve(point.y, size.height, result.y);
}

int64_t squared_distance(Point a, Point b) noexcept {
    const int64_t dx = int64_t(a.x) - b.x, dy = int64_t(a.y) - b.y;

    return dx * dx + dy * dy;
}

} // namespace

bool GradientState::init(const Gradient &value, Size dimensions) noexcept {
    gradient = &value;
    size = dimensions;
    clipped = false;

    if (value.direction_ == GradientDirection::None)
        return true;

    if (!value.count_ || unsigned(value.extend_) > unsigned(GradientExtend::Reflect))
        return false;

    if (value.direction_ == GradientDirection::Horizontal || value.direction_ == GradientDirection::Vertical)
        return true;

    Point end, focal_extent, end_extent;

    if (size.width > 16383 || size.height > 16383 || !resolve(value.start_, size, start))
        return false;

    switch (value.direction_) {

        case GradientDirection::Linear: {
            if (!resolve(value.end_, size, end))
                return false;

            const int64_t dx = end.x - start.x, dy = end.y - start.y;
            int64_t       length = dx * dx + dy * dy;

            if (!length)
                length = 1;

            a = dx * 65536 / length;
            b = dy * 65536 / length;
            c = (start.x * dx + start.y * dy) * 65536 / length;
            return true;
        }

        case GradientDirection::Radial: {
            if (!resolve(value.end_, size, end) || !resolve(value.focal_extent_, size, focal_extent) ||
                !resolve(value.end_extent_, size, end_extent))
                return false;

            r0 = square_root(uint64_t(squared_distance(start, focal_extent)));

            const int64_t r1 = square_root(uint64_t(squared_distance(end, end_extent)));
            const int64_t dr = r1 - r0, dx = end.x - start.x, dy = end.y - start.y;

            if (!r1 || r0 > 32767 || r1 > 32767 || (!dx && !dy && !dr))
                return false;

            a4 = 4 * (dr * dr - dx * dx - dy * dy);
            bpx = 2 * dx;
            bpy = 2 * dy;
            bc = 2 * (r0 * dr - start.x * dx - start.y * dy);
            inv_dr = dr ? (int64_t(1) << 24) / dr : 0;
            inv_a4 = a4 ? (int64_t(1) << 29) / a4 : 0;
            clipped = value.extend_ == GradientExtend::Pad && dx * dx + dy * dy < dr * dr;

            if (clipped) {
                const Point   center = r1 > r0 ? end : start;
                const int32_t radius = int32_t(r1 > r0 ? r1 : r0);

                radial_clip = { center.x - radius, center.y - radius, center.x + radius, center.y + radius };
            }
            return true;
        }

        case GradientDirection::Conical: {
            alpha = value.start_angle_;

            int32_t beta = value.end_angle_;

            if (beta <= alpha)
                beta += 360;

            inv_angle = 65536 / (beta - alpha);
            return true;
        }

        default:
            return false;
    }
}

Color32 GradientState::calculate(int32_t range, int32_t position) const noexcept {
    const GradientStop *stops = gradient->stops_;
    const uint8_t       last = gradient->count_ - 1;

    if (position <= (int64_t(stops[0].position) * range >> 8))
        return Color32::from_color(stops[0].color, stops[0].opacity);

    if (position >= (int64_t(stops[last].position) * range >> 8))
        return Color32::from_color(stops[last].color, stops[last].opacity);

    for (uint8_t i = 1; i <= last; ++i) {
        const int32_t high = int32_t(int64_t(stops[i].position) * range >> 8);

        if (position > high)
            continue;

        const int32_t  low = int32_t(int64_t(stops[i - 1].position) * range >> 8);
        const uint32_t weight = uint32_t(int64_t(position - low) * 255 / (high - low));
        const uint32_t inverse = 255 - weight;
        const Color    one = stops[i - 1].color, two = stops[i].color;

        return Color32::from_color(Color::rgb(uint8_t(divide_255(two.red * weight + one.red * inverse)), uint8_t(divide_255(two.green * weight + one.green * inverse)), uint8_t(divide_255(two.blue * weight + one.blue * inverse))), uint8_t(divide_255(stops[i].opacity * weight + stops[i - 1].opacity * inverse)));
    }
    return {};
}

uint8_t GradientState::extend(int64_t position) const noexcept {
    if (gradient->extend_ == GradientExtend::Repeat)
        return uint8_t(uint64_t(position) & 255);

    if (gradient->extend_ == GradientExtend::Reflect) {
        const uint16_t value = uint16_t(uint64_t(position) & 511);

        return uint8_t(value > 255 ? value ^ 511 : value);
    }
    return uint8_t(position < 0 ? 0 : position > 255 ? 255
                                                     : position);
}

void GradientState::prepare() noexcept {
    if (gradient->direction_ >= GradientDirection::Linear) {
        for (int32_t i = 0; i < 256; ++i)
            colors[i] = calculate(256, i);
    }
}

void GradientState::row(int32_t x, int32_t y, int32_t width, Color32 *output) const noexcept {
    const GradientDirection direction = gradient->direction_;

    if (direction == GradientDirection::Vertical) {
        const Color32 color = calculate(size.height, y);

        for (int32_t i = 0; i < width; ++i)
            output[i] = color;
        return;
    }

    int64_t linear = x * a + y * b - c;
    int64_t rb = x * bpx + y * bpy + bc;
    int64_t distance = squared_distance({ x, y }, start);
    int64_t dc = 2 * (int64_t(x) - start.x) + 1;

    for (int32_t i = 0; i < width; ++i) {
        if (direction == GradientDirection::Horizontal) {
            output[i] = calculate(size.width, x + i);
        } else if (direction == GradientDirection::Linear) {
            output[i] = colors[extend(linear >> 8)];
            linear += a;
        } else if (direction == GradientDirection::Conical) {
            const int32_t dx = x + i - start.x, dy = y - start.y;
            int32_t       degrees = dx || dy ? angle(dy, dx) - alpha : 0;

            if (degrees < 0)
                degrees += 360;
            output[i] = colors[extend((int64_t(degrees) * inv_angle) >> 8)];
        } else {
            int64_t       position;
            const int64_t rc = r0 * r0 - distance;

            if (clipped && (x + i < radial_clip.x1 || x + i >= radial_clip.x2 || y < radial_clip.y1 || y >= radial_clip.y2)) {
                position = 255;
            } else if (!a4) {
                position = rb ? -rc * 256 / rb : 0;
            } else if (bpx || bpy) {
                const int64_t det = (rb >> 4) * (rb >> 4) - (a4 >> 4) * (rc >> 4);

                position = det < 0 ? 0 : (square_root(uint64_t(det)) - (rb >> 4)) * inv_a4 >> 16;
            } else {
                position = (square_root(uint64_t(distance)) - r0) * inv_dr >> 16;
            }
            output[i] = colors[extend(position)];
            rb += bpx;
            distance += dc;
            dc += 2;
        }
    }
}

} // namespace lacon
