/* Adapted from LVGL 9.5 e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/misc/lv_grad.c (descriptor initialization). */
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

#include "gradient.hpp"

namespace lacon {

bool Gradient::add_stop(uint8_t position, Color color, uint8_t opacity) noexcept {
    if (count_ == max_stops || (count_ && position < stops_[count_ - 1].position))
        return false;

    stops_[count_++] = { color, opacity, position };
    return true;
}

GradientStop Gradient::stop(uint8_t index) const noexcept {
    return index < count_ ? stops_[index] : GradientStop {};
}

void Gradient::set_linear(Point start, Point end, GradientExtend extend) noexcept {
    direction_ = GradientDirection::Linear;
    start_ = start;
    end_ = end;
    extend_ = extend;
}

void Gradient::set_radial(Point center, Point extent, GradientExtend extend) noexcept {
    direction_ = GradientDirection::Radial;
    start_ = end_ = focal_extent_ = center;
    end_extent_ = extent;
    extend_ = extend;
}

void Gradient::set_focal(Point center, Point extent) noexcept {
    start_ = center;
    focal_extent_ = extent;
}

void Gradient::set_conical(Point center, int32_t start_angle, int32_t end_angle, GradientExtend extend) noexcept {
    direction_ = GradientDirection::Conical;
    start_ = center;
    start_angle_ = (start_angle % 360 + 360) % 360;
    end_angle_ = (end_angle % 360 + 360) % 360;
    extend_ = extend;
}

} // namespace lacon
