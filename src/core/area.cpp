/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79: src/misc/lv_area.h, lv_area.c and the standalone geometry function lv_image_buf_get_transformed_area in src/draw/lv_draw_image.c. */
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

#include "area.hpp"
#include "math.hpp"

namespace lacon {

Area Area::from_position_size(Point position, Size size) noexcept {
    return { position.x, position.y, position.x + size.width - 1, position.y + size.height - 1 };
}

int32_t Area::width() const noexcept {
    return x2 - x1 + 1;
}

int32_t Area::height() const noexcept {
    return y2 - y1 + 1;
}

Size Area::size() const noexcept {
    return { width(), height() };
}

bool Area::empty() const noexcept {
    return x2 < x1 || y2 < y1;
}

uint64_t Area::pixel_count() const noexcept {
    return empty() ? 0 : uint64_t(width()) * height();
}

void Area::set_position(Point position) noexcept {
    const Size old_size = size();

    *this = from_position_size(position, old_size);
}

void Area::set_size(Size size) noexcept {
    x2 = x1 + size.width - 1;
    y2 = y1 + size.height - 1;
}

void Area::move(int32_t dx, int32_t dy) noexcept {
    x1 += dx;
    x2 += dx;
    y1 += dy;
    y2 += dy;
}

void Area::increase(int32_t horizontal, int32_t vertical) noexcept {
    x1 -= horizontal;
    x2 += horizontal;
    y1 -= vertical;
    y2 += vertical;
}

bool Area::contains(Point point) const noexcept {
    return point.x >= x1 && point.x <= x2 && point.y >= y1 && point.y <= y2;
}

bool Area::contains(const Area &other) const noexcept {
    return !other.empty() && other.x1 >= x1 && other.y1 >= y1 && other.x2 <= x2 && other.y2 <= y2;
}

bool Area::intersects(const Area &other) const noexcept {
    return !empty() && !other.empty() && x1 <= other.x2 && x2 >= other.x1 &&
           y1 <= other.y2 && y2 >= other.y1;
}

bool Area::intersect(const Area &other, Area &result) const noexcept {
    result = { max(x1, other.x1), max(y1, other.y1), min(x2, other.x2), min(y2, other.y2) };
    return !result.empty();
}

Area Area::joined(const Area &other) const noexcept {
    if (empty()) {
        return other;
    }

    if (other.empty()) {
        return *this;
    }

    return { min(x1, other.x1), min(y1, other.y1), max(x2, other.x2), max(y2, other.y2) };
}

int8_t Area::difference(const Area &other, Area result[4]) const noexcept {
    if (!intersects(other)) {
        return -1;
    }

    if (other.contains(*this)) {
        return 0;
    }

    // lv_area_diff: top, bottom, left, right; side strips exclude top/bottom.
    int8_t        count = 0;
    const int32_t side_y1 = max(y1, other.y1);
    const int32_t side_y2 = min(y2, other.y2);

    if (other.y1 > y1) {
        result[count++] = { x1, y1, x2, other.y1 - 1 };
    }

    if (other.y2 < y2) {
        result[count++] = { x1, other.y2 + 1, x2, y2 };
    }

    if (other.x1 > x1) {
        result[count++] = { x1, side_y1, other.x1 - 1, side_y2 };
    }

    if (other.x2 < x2) {
        result[count++] = { other.x2 + 1, side_y1, x2, side_y2 };
    }

    return count;
}

// lv_point_array_transform arithmetic, widened before multiplication.
// Signed right shifts preserve LVGL's fixed-point rounding on GCC/Clang targets.
static void transform_coordinates(Point point, int32_t angle, uint16_t scale_x, uint16_t scale_y, Point pivot, bool scale_first, int64_t &result_x, int64_t &result_y) noexcept {
    int64_t x = int64_t(point.x) - pivot.x;
    int64_t y = int64_t(point.y) - pivot.y;

    angle %= 3600;
    if (angle < 0) {
        angle += 3600;
    }

    if (angle == 0) {
        result_x = ((x * scale_x) >> 8) + pivot.x;
        result_y = ((y * scale_y) >> 8) + pivot.y;
        return;
    }

    const int32_t low = angle / 10;
    const int32_t remainder = angle % 10;
    const int32_t sine = ((sin_degrees(low) * (10 - remainder) + sin_degrees(low + 1) * remainder) / 10) >> 5;
    const int32_t cosine = ((cos_degrees(low) * (10 - remainder) + cos_degrees(low + 1) * remainder) / 10) >> 5;

    if (scale_first) {
        x *= scale_x;
        y *= scale_y;
        result_x = ((cosine * x - sine * y) >> 18) + pivot.x;
        result_y = ((sine * x + cosine * y) >> 18) + pivot.y;
    } else {
        result_x = (((cosine * x - sine * y) * scale_x) >> 18) + pivot.x;
        result_y = (((sine * x + cosine * y) * scale_y) >> 18) + pivot.y;
    }
}

bool transform_point(Point &point, int32_t angle, uint16_t scale_x, uint16_t scale_y, Point pivot, bool scale_first) noexcept {
    int64_t x;
    int64_t y;

    transform_coordinates(point, angle, scale_x, scale_y, pivot, scale_first, x, y);
    if (x < coord_min || x > coord_max || y < coord_min || y > coord_max) {
        return false;
    }

    point = { static_cast<int32_t>(x), static_cast<int32_t>(y) };
    return true;
}

bool transform_area(Area &area, int32_t angle, uint16_t scale_x, uint16_t scale_y, Point pivot, bool scale_first) noexcept {
    if (area.empty()) {
        return true;
    }

    const Point corners[4] = {
        {area.x1,      area.y1    },
        { area.x2 + 1, area.y1    },
        { area.x1,     area.y2 + 1},
        { area.x2 + 1, area.y2 + 1}
    };
    int64_t x1 = INT64_MAX;
    int64_t y1 = INT64_MAX;
    int64_t x2 = INT64_MIN;
    int64_t y2 = INT64_MIN;

    for (const Point &corner : corners) {
        int64_t x;
        int64_t y;

        transform_coordinates(corner, angle, scale_x, scale_y, pivot, scale_first, x, y);
        x1 = x < x1 ? x : x1;
        y1 = y < y1 ? y : y1;
        x2 = x > x2 ? x : x2;
        y2 = y > y2 ? y : y2;
    }

    --x2;
    --y2;
    if (x1 < coord_min || x1 > coord_max || y1 < coord_min || y1 > coord_max ||
        x2 > coord_max || y2 > coord_max) {
        return false;
    }

    area = { static_cast<int32_t>(x1), static_cast<int32_t>(y1), static_cast<int32_t>(x2), static_cast<int32_t>(y2) };
    return true;
}

} // namespace lacon
