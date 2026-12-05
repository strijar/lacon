// LVGL Spinbox adaptation; provenance and MIT notice: spinbox.cpp.

#ifndef LACON_WIDGETS_SPINBOX_HPP
#define LACON_WIDGETS_SPINBOX_HPP

#include "textarea.hpp"

namespace lacon {

// Fixed decimal representation of an int64 value (up to ten digits), no floating point.
// Textarea provides styles, drawing and pointer cursor positioning. Free text,
// multiline and password setters reject changes, including through a base pointer.

class Spinbox : public Textarea {
  public:
    explicit Spinbox(Object *parent = nullptr) noexcept;
    ~Spinbox() noexcept override;

    // Initial text allocation may fail; any successful value/range/format setter recovers.

    bool valid() const noexcept {
        return initialized_;
    }

    int64_t value() const noexcept {
        return value_;
    }

    int64_t minimum() const noexcept {
        return minimum_;
    }

    int64_t maximum() const noexcept {
        return maximum_;
    }

    uint32_t step() const noexcept {
        return step_;
    }

    uint32_t digit_count() const noexcept {
        return digits_;
    }

    uint32_t decimal_position() const noexcept {
        return decimal_;
    }

    bool rollover() const noexcept {
        return rollover_;
    }

    void set_rollover(bool enabled) noexcept {
        rollover_ = enabled;
    }

    // Number changes, including programmatic changes, emit ValueChanged/null param
    // after text/cursor/state commit. False means invalid input, allocation failure
    // (old state preserved), or deletion in a callback. No access after dispatch.

    bool set_value(int64_t value) noexcept;                    // Clamp to range.
    bool set_range(int64_t minimum, int64_t maximum) noexcept; // Must fit digit format.

    // 1..10 digits, separator after 1..digits-1 digits; zero hides the separator.
    // A smaller format clamps range/value and reduces the selected step if needed.

    bool set_digit_format(uint32_t digits, uint32_t decimal_position = 0) noexcept;
    bool set_step(uint32_t step) noexcept; // Power of ten, within digits/range magnitude.
    void step_next() noexcept;
    void step_previous() noexcept;
    bool increment() noexcept;
    bool decrement() noexcept;
    void on_event(Event &event) noexcept override;

  protected:
    bool text_editable() const noexcept override {
        return false;
    }

  private:
    bool     apply(int64_t value, int64_t minimum, int64_t maximum, uint32_t digits, uint32_t decimal, uint32_t step) noexcept;
    uint32_t step_limit() const noexcept;
    void     update_cursor() noexcept;
    void     select_cursor_digit() noexcept;
    int64_t  value_ = 0;
    int64_t  minimum_ = -99999;
    int64_t  maximum_ = 99999;
    uint32_t step_ = 1;
    uint32_t digits_ = 5;
    uint32_t decimal_ = 0;
    bool     rollover_ = false;
    bool     initialized_ = false;
};

} // namespace lacon

#endif
