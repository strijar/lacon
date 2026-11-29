// Adapted from LVGL widgets/slider/lv_slider.c and bar/lv_bar.c; MIT notice: slider.cpp.
#ifndef LACON_WIDGETS_SLIDER_HPP
#define LACON_WIDGETS_SLIDER_HPP

#include "core/object.hpp"

namespace lacon {

enum class SliderOrientation : uint8_t {
    Auto,
    Horizontal,
    Vertical
};

// Single-value, synchronous slider. No owned resources or constructor allocation.
// Main is the track; Indicator and Knob use ordinary rectangle styles.
// Set geometry/styles explicitly. Main padding insets the indicator; Knob padding
// enlarges the handle beyond the track. Ancestors still clip drawing and input.

class Slider : public Object {
  public:
    bool focusable() const noexcept override {
        return true;
    }

    explicit Slider(Object *parent = nullptr) noexcept;
    ~Slider() noexcept override;

    // Full int32 range, including equal endpoints. Descending endpoints reverse
    // the direction; getters return the sorted limits. Setters clamp the value.
    // Programmatic changes do not send ValueChanged, matching LVGL.

    void set_range(int32_t minimum, int32_t maximum) noexcept;
    void set_value(int32_t value) noexcept;

    int32_t minimum() const noexcept {
        return minimum_;
    }

    int32_t maximum() const noexcept {
        return maximum_;
    }

    int32_t value() const noexcept {
        return value_;
    }

    bool reversed() const noexcept {
        return reversed_;
    }

    bool              set_orientation(SliderOrientation orientation) noexcept;
    SliderOrientation orientation() const noexcept {
        return orientation_;
    }

    bool dragging() const noexcept {
        return dragging_ && (state() & State::Pressed) != State::Default;
    }

    // Pointer changes send ValueChanged with null param. Keyboard arrows change
    // by one and report ValueChanged even at the limit, matching LVGL.
    // Source/ancestor deletion in that callback is supported. A tap updates on
    // release; drag begins at PointerInput::drag_limit. Cancellation keeps value.

    void on_event(Event &event) noexcept override;
    bool on_draw(Layer &layer) const noexcept override;

  protected:
    int32_t extra_draw_size() const noexcept override;
    bool    press_locked() const noexcept override {
        return true;
    }

    ScrollDirection scroll_chain_direction() const noexcept override;

  private:
    bool horizontal() const noexcept;
    bool track_area(Area &track) const noexcept;
    void update_value(Point point) noexcept; // May destroy this; no access after callback.

    int32_t           minimum_ = 0;
    int32_t           maximum_ = 100;
    int32_t           value_ = 0;
    SliderOrientation orientation_ = SliderOrientation::Auto;
    Point             pressed_point_;
    bool              reversed_ = false;
    bool              dragging_ = false;
    bool              pressing_ = false;
};

} // namespace lacon
#endif
