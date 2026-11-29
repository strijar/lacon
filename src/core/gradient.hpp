// Adapted from LVGL src/misc/lv_grad.h and lv_grad.c.
// Provenance and MIT notice: gradient.cpp.
#ifndef LACON_CORE_GRADIENT_HPP
#define LACON_CORE_GRADIENT_HPP

#include "area.hpp"
#include "style.hpp"

namespace lacon {

enum class GradientExtend : uint8_t { Pad,
                                      Repeat,
                                      Reflect };

struct GradientStop {
    Color   color;
    uint8_t opacity = 255;
    uint8_t position = 0; // 0..255, as in LVGL.
};

// Small value descriptor, no allocation. Styles borrow it; draw tasks copy it.
// Shared changes require invalidating the affected objects, as with shared Style.

class Gradient {
  public:
    static constexpr uint8_t max_stops = 8;

    // Stops must be ordered (equal positions allow hard edges). Failure leaves
    // the descriptor unchanged. One stop is a constant color/opacity.

    bool add_stop(uint8_t position, Color color, uint8_t opacity = 255) noexcept;

    void clear_stops() noexcept {
        count_ = 0;
    }

    uint8_t stop_count() const noexcept {
        return count_;
    }

    GradientStop      stop(uint8_t index) const noexcept;

    GradientDirection direction() const noexcept {
        return direction_;
    }

    void set_horizontal() noexcept {
        direction_ = GradientDirection::Horizontal;
    }

    void set_vertical() noexcept {
        direction_ = GradientDirection::Vertical;
    }

    void disable() noexcept {
        direction_ = GradientDirection::None;
    }

    // Points are relative to the filled rectangle, in pixels or percent().
    // Complex gradients accept dimensions <= 16383 and resolved coordinates
    // in -16383..16383, radii <= 32767. Layer::fill rejects invalid geometry.

    void set_linear(Point start, Point end, GradientExtend extend = GradientExtend::Pad) noexcept;
    void set_radial(Point center, Point extent, GradientExtend extend = GradientExtend::Pad) noexcept;

    // A point on the focal circle, avoiding arithmetic on encoded percentages.
    // Call after set_radial; default focal circle has radius zero at end center.

    void set_focal(Point center, Point extent) noexcept;

    // Integer degrees, clockwise, zero at the right. Equal angles mean 360 degrees.

    void set_conical(Point center, int32_t start_angle = 0, int32_t end_angle = 360, GradientExtend extend = GradientExtend::Pad) noexcept;

  private:
    friend struct GradientState;

    GradientStop      stops_[max_stops] {};
    uint8_t           count_ = 0;
    GradientDirection direction_ = GradientDirection::None;
    GradientExtend    extend_ = GradientExtend::Pad;
    Point             start_, end_, focal_extent_, end_extent_;
    int32_t           start_angle_ = 0, end_angle_ = 360;
};

} // namespace lacon
#endif // LACON_CORE_GRADIENT_HPP
