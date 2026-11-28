// Adapted from LVGL src/misc/lv_area.h; provenance and MIT notice: area.cpp.

#ifndef LACON_CORE_AREA_HPP
#define LACON_CORE_AREA_HPP

#include <stdint.h>

namespace lacon {

// LVGL's plain pixel range; encoded dimensions are only resolved by layout.

constexpr int32_t  coord_max = (1 << 29) - 1;
constexpr int32_t  coord_min = -coord_max;
constexpr uint16_t scale_one = 256;

// LVGL lv_area.h special-coordinate encoding. Raw Area/Point stay pixel-only.

constexpr int32_t size_content = (1 << 29) | coord_max;
constexpr int32_t percent_max = (coord_max - 1) / 2;

constexpr int32_t percent(int32_t value) noexcept {
    return (1 << 29) | (value < 0 ? percent_max - (value < -percent_max ? -percent_max : value)
                                  : (value > percent_max ? percent_max : value));
}

constexpr bool is_percent(int32_t value) noexcept {
    return (value & (3 << 29)) == (1 << 29) && value != size_content;
}

constexpr int32_t percent_value(int32_t value) noexcept {
    return (value & coord_max) > percent_max ? percent_max - (value & coord_max) : (value & coord_max);
}

struct Point {
    int32_t x = 0;
    int32_t y = 0;
};

struct Size {
    int32_t width = 0;
    int32_t height = 0;
};

// Inclusive bounds, as in LVGL: x1 == x2 is one pixel wide.
// Empty if x2 < x1 or y2 < y1. width()/height() retain LVGL's raw +1 formula.
// For raw area operations the caller keeps coordinates/results in the plain
// pixel range and sizes nonnegative. A zero-size far edge may be coord_min - 1.

struct Area {
    int32_t x1 = 0;
    int32_t y1 = 0;
    int32_t x2 = -1;
    int32_t y2 = -1;

    static Area from_position_size(Point position, Size size) noexcept;

    int32_t  width() const noexcept;
    int32_t  height() const noexcept;
    Size     size() const noexcept;
    bool     empty() const noexcept;
    uint64_t pixel_count() const noexcept;

    void set_position(Point position) noexcept;
    void set_size(Size size) noexcept;
    void move(int32_t dx, int32_t dy) noexcept;
    void increase(int32_t horizontal, int32_t vertical) noexcept;

    bool contains(Point point) const noexcept;
    bool contains(const Area &other) const noexcept;
    bool intersects(const Area &other) const noexcept;

    // False leaves an empty/invalid intersection in result, as in LVGL.
    // result may alias either input.

    bool intersect(const Area &other, Area &result) const noexcept;
    Area joined(const Area &other) const noexcept; // Bounding union; empty inputs ignored.

    // Subtract other into up to four disjoint rectangles, in LVGL order.
    // -1: no intersection, 0: fully covered. result must not alias inputs.

    int8_t difference(const Area &other, Area result[4]) const noexcept;
};

// LVGL fixed-point transform: angle in tenths of a degree, scale 256 = 100%.
// Returns false without changing the input if the result exceeds pixel range.

bool transform_point(Point &point, int32_t angle, uint16_t scale_x, uint16_t scale_y, Point pivot, bool scale_first = true) noexcept;

// Bounding rectangle of transformed outer corners, following LVGL's
// lv_image_buf_get_transformed_area arithmetic (max corner minus one).
// False leaves area unchanged on a coordinate-range error. Empty input is unchanged.

bool transform_area(Area &area, int32_t angle, uint16_t scale_x, uint16_t scale_y, Point pivot, bool scale_first = true) noexcept;

} // namespace lacon

#endif // LACON_CORE_AREA_HPP
