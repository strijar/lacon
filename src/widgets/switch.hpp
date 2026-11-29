// LVGL Switch adaptation; provenance and MIT notice: switch.cpp.
#ifndef LACON_WIDGETS_SWITCH_HPP
#define LACON_WIDGETS_SWITCH_HPP

#include "core/object.hpp"

namespace lacon {

enum class SwitchOrientation : uint8_t {
    Auto,
    Horizontal,
    Vertical
};

// Two positions backed by State::Checked, with no separate value or allocation.
// Main/Indicator/Knob geometry and styles are configured by the application.
// Knob padding may be negative (inset) or positive (outset), as in LVGL.

class Switch : public Object {
  public:
    bool focusable() const noexcept override {
        return true;
    }

    explicit Switch(Object *parent = nullptr) noexcept;
    ~Switch() noexcept override;

    bool checked() const noexcept {
        return (state() & State::Checked) != State::Default;
    }

    // Preserves all other state bits. No ValueChanged for programmatic changes.

    void              set_checked(bool checked) noexcept;
    bool              set_orientation(SwitchOrientation orientation) noexcept;
    SwitchOrientation orientation() const noexcept {
        return orientation_;
    }

    // Pointer or keyboard release without scrolling toggles Checked; arrows set
    // Checked (Right/Up) or clear it (Left/Down), then send ValueChanged with
    // null param, before application Released callbacks. Cancellation does not.
    // Callbacks may delete this or an ancestor; no member access follows dispatch.

    void on_event(Event &event) noexcept override;
    bool on_draw(Layer &layer) const noexcept override;

  protected:
    int32_t extra_draw_size() const noexcept override;
    bool    press_locked() const noexcept override {
        return true;
    }

  private:
    bool              horizontal() const noexcept;
    SwitchOrientation orientation_ = SwitchOrientation::Auto;
};

} // namespace lacon
#endif
