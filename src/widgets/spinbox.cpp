/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * widgets/spinbox/lv_spinbox.c: formatting, decimal step, pointer/key selection,
 * range saturation, rollover and zero crossing. Textarea remains the base class.
 * int64 intermediates avoid int32 overflow/abs(INT32_MIN). No encoder or free text. */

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

#include "spinbox.hpp"
#include "input/pointer_input.hpp"

namespace lacon {

namespace {

int64_t power10(uint32_t digits) noexcept {
    int64_t result = 1;

    while (digits--)
        result *= 10;

    return result;
}

uint32_t limit(int32_t low, int32_t high, uint32_t digits) noexcept {
    const int64_t a = low < 0 ? -int64_t(low) : low;
    const int64_t b = high < 0 ? -int64_t(high) : high;
    const int64_t magnitude = a > b ? a : b;
    const int64_t format_limit = power10(digits - 1);

    return uint32_t(magnitude < 1 ? 1 : magnitude < format_limit ? magnitude
                                                                 : format_limit);
}

int32_t bounded(int64_t value, int32_t low, int32_t high) noexcept {
    return int32_t(value < low ? low : value > high ? high
                                                    : value);
}

} // namespace

Spinbox::Spinbox(Object *parent) noexcept
    : Textarea(parent) {
    apply(value_, minimum_, maximum_, digits_, decimal_, step_);
}

Spinbox::~Spinbox() noexcept = default;

bool Spinbox::apply(int32_t value, int32_t low, int32_t high, uint32_t digits, uint32_t decimal, uint32_t step) noexcept {
    value = bounded(value, low, high);

    const uint32_t maximum_step = limit(low, high, digits);

    while (step > maximum_step)
        step /= 10;

    char  buffer[14];
    char *out = buffer;

    if (low < 0)
        *out++ = value < 0 ? '-' : '+';

    int64_t magnitude = value < 0 ? -int64_t(value) : value;
    int64_t divisor = power10(digits - 1);

    for (uint32_t i = 0; i < digits; ++i) {
        if (decimal && i == decimal)
            *out++ = '.';

        *out++ = char('0' + magnitude / divisor);
        magnitude %= divisor;
        divisor /= 10;
    }

    *out = 0;

    if (!set_text_silent(buffer))
        return false;

    const bool changed = value_ != value;

    value_ = value;
    minimum_ = low;
    maximum_ = high;
    digits_ = digits;
    decimal_ = decimal;
    step_ = step;
    initialized_ = true;
    update_cursor();

    return !changed || send_event(EventCode::ValueChanged);
}

bool Spinbox::set_value(int32_t value) noexcept {
    return apply(value, minimum_, maximum_, digits_, decimal_, step_);
}

bool Spinbox::set_range(int32_t low, int32_t high) noexcept {
    const int64_t bound = power10(digits_) - 1;

    if (low > high || int64_t(low) < -bound || int64_t(high) > bound)
        return false;

    return apply(value_, low, high, digits_, decimal_, step_);
}

bool Spinbox::set_digit_format(uint32_t digits, uint32_t decimal) noexcept {
    if (!digits || digits > 10 || decimal >= digits)
        return false;

    const int64_t bound = power10(digits) - 1;
    const int32_t low = bounded(minimum_, int32_t(bound > INT32_MAX ? INT32_MIN : -bound), int32_t(bound > INT32_MAX ? INT32_MAX : bound));
    const int32_t high = bounded(maximum_, int32_t(bound > INT32_MAX ? INT32_MIN : -bound), int32_t(bound > INT32_MAX ? INT32_MAX : bound));

    return apply(value_, low, high, digits, decimal, step_);
}

uint32_t Spinbox::step_limit() const noexcept {
    return limit(minimum_, maximum_, digits_);
}

void Spinbox::update_cursor() noexcept {
    uint32_t position = digits_ - 1;

    for (uint32_t s = step_; s >= 10; s /= 10)
        --position;

    if (decimal_ && position >= decimal_)
        ++position;

    if (minimum_ < 0)
        ++position;

    Textarea::set_cursor_position(position);
}

bool Spinbox::set_step(uint32_t step) noexcept {
    if (!step || step > step_limit())
        return false;

    uint32_t n = step;

    while (n > 1 && n % 10 == 0)
        n /= 10;

    if (n != 1)
        return false;

    step_ = step;
    update_cursor();

    return true;
}

void Spinbox::step_next() noexcept {
    set_step(step_ > 1 ? step_ / 10 : 1);
}

void Spinbox::step_previous() noexcept {
    if (uint64_t(step_) * 10 <= step_limit())
        set_step(step_ * 10);
}

bool Spinbox::increment() noexcept {
    int64_t v = value_;

    if (v < 0 && v + step_ > 0)
        v = -(int64_t(step_) + v);

    v += step_;

    if (v > maximum_)
        v = rollover_ && value_ == maximum_ ? minimum_ : maximum_;

    return set_value(bounded(v, minimum_, maximum_));
}

bool Spinbox::decrement() noexcept {
    int64_t v = value_;

    if (v > 0 && v - step_ < 0)
        v = int64_t(step_) - v;

    v -= step_;

    if (v < minimum_)
        v = rollover_ && value_ == minimum_ ? maximum_ : minimum_;

    return set_value(bounded(v, minimum_, maximum_));
}

void Spinbox::select_cursor_digit() noexcept {
    if (!initialized_)
        return;

    uint32_t position = cursor_position();

    if (position >= length())
        position = length() - 1;

    if (text()[position] == '.' && position)
        --position;

    const uint32_t sign = minimum_ < 0 ? 1 : 0;

    if (position < sign)
        position = sign;

    position -= sign;

    if (decimal_ && position > decimal_)
        --position;

    uint32_t step = uint32_t(power10(digits_ - 1 - position));

    while (step > step_limit())
        step /= 10;

    set_step(step);
}

void Spinbox::on_event(Event &event) noexcept {
    // Intercept Key before Textarea can edit its string independently of value.

    if (event.code() == EventCode::Key) {
        Object::on_event(event);

        if (event.stopped() || (state() & State::Disabled) != State::Default)
            return;

        const uint32_t key = event.key();

        if (key == uint32_t(Key::Right))
            step_next();
        else if (key == uint32_t(Key::Left))
            step_previous();
        else if (key == uint32_t(Key::Up) || key == '+')
            increment();
        else if (key == uint32_t(Key::Down) || key == '-')
            decrement();
        else if (key == uint32_t(Key::Home)) {
            uint32_t s = 1;

            while (uint64_t(s) * 10 <= step_limit())
                s *= 10;

            set_step(s);
        } else if (key == uint32_t(Key::End))
            set_step(1);
        else if (key == uint32_t(Key::Enter))
            send_event(EventCode::Ready);
        return;
    }

    Textarea::on_event(event);

    if (event.stopped() || (state() & State::Disabled) != State::Default)
        return;

    if (event.code() == EventCode::Released) {
        const auto *input = static_cast<const PointerInput *>(event.param());

        if (!input || !input->scrolling())
            select_cursor_digit();
    }
}

} // namespace lacon
