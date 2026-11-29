/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/widgets/switch/lv_switch.c (indicator/knob geometry, orientation, extent),
 * src/core/lv_obj.c (CHECKABLE release transition and ValueChanged).
 * No animation, RTL, radio groups, keyboard or encoder. */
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

#include "switch.hpp"
#include "core/math.hpp"
#include "draw/draw.hpp"
#include "input/pointer_input.hpp"

namespace lacon {

Switch::Switch(Object *parent) noexcept
    : Object(parent) {
}

Switch::~Switch() noexcept {
    invalidate(); // Invalidate the derived extent before the base destructor.
}

void Switch::set_checked(bool checked) noexcept {
    if (checked == this->checked())
        return;

    set_state(checked ? state() | State::Checked : State(uint16_t(state()) & ~uint16_t(State::Checked)));
}

bool Switch::horizontal() const noexcept {
    return orientation_ == SwitchOrientation::Horizontal ||
           (orientation_ == SwitchOrientation::Auto && width() >= height());
}

bool Switch::set_orientation(SwitchOrientation orientation) noexcept {
    if (orientation != SwitchOrientation::Auto && orientation != SwitchOrientation::Horizontal &&
        orientation != SwitchOrientation::Vertical)
        return false;

    invalidate();
    orientation_ = orientation;
    invalidate();
    return true;
}

int32_t Switch::extra_draw_size() const noexcept {
    const StyleProperty sides[] = { StyleProperty::PadLeft, StyleProperty::PadRight, StyleProperty::PadTop, StyleProperty::PadBottom };
    int32_t             padding = 0;

    for (StyleProperty side : sides)
        padding = max(padding, clamp(style_value(side, Part::Knob).number, 0, coord_max));

    // Explicit orientation can put a knob wider than the track along its axis.

    const int32_t overflow = max(0, horizontal() ? height() - width() : width() - height());

    return int32_t(min(coord_max - padding, overflow + 2) + padding);
}

void Switch::on_event(Event &event) noexcept {
    const bool was_pressed = (state() & State::Pressed) != State::Default;

    Object::on_event(event);
    if (event.stopped())
        return;
    if (event.code() == EventCode::Key && (state() & State::Disabled) == State::Default) {
        const uint32_t key = event.key();

        if (key != uint32_t(Key::Right) && key != uint32_t(Key::Up) && key != uint32_t(Key::Left) && key != uint32_t(Key::Down) && key != '+' && key != '-')
            return;
        set_checked(key == uint32_t(Key::Right) || key == uint32_t(Key::Up) || key == '+');
        send_event(EventCode::ValueChanged);
        return;
    }
    if (event.code() != EventCode::Released || !was_pressed ||
        (state() & State::Disabled) != State::Default)
        return;

    const auto *input = static_cast<const PointerInput *>(event.param());

    if (input && input->scrolling())
        return;

    set_checked(!checked());
    send_event(EventCode::ValueChanged); // May destroy this; no member access afterward.
}

bool Switch::on_draw(Layer &layer) const noexcept {
    if (!Object::on_draw(layer))
        return false;
    if (area().empty())
        return true;

    const int32_t left = content_space(BorderSide::Left);
    const int32_t right = content_space(BorderSide::Right);
    const int32_t top = content_space(BorderSide::Top);
    const int32_t bottom = content_space(BorderSide::Bottom);

    if (left < 0 || right < 0 || top < 0 || bottom < 0)
        return false;

    Area indicator = area();

    indicator.x1 += left;
    indicator.x2 -= right;
    indicator.y1 += top;
    indicator.y2 -= bottom;

    if (!draw_part(layer, indicator, Part::Indicator))
        return false;

    Area          knob = area();
    const bool    hor = horizontal();
    const int32_t diameter = hor ? height() : width();
    const int32_t travel = (hor ? width() : height()) - diameter;
    const int32_t offset = checked() ? travel : 0;

    if (hor) {
        knob.x1 += offset;
        knob.x2 = knob.x1 + diameter - 1;
    } else {
        knob.y2 -= offset;
        knob.y1 = knob.y2 - diameter + 1;
    }

    const StyleProperty sides[] = { StyleProperty::PadLeft, StyleProperty::PadRight, StyleProperty::PadTop, StyleProperty::PadBottom };
    int32_t             pads[4];

    for (unsigned i = 0; i < 4; ++i) {
        pads[i] = style_value(sides[i], Part::Knob).number;
        if (pads[i] < coord_min || pads[i] > coord_max)
            return false;
    }

    knob.x1 = max(coord_min, knob.x1 - pads[0]);
    knob.x2 = min(coord_max, knob.x2 + pads[1]);
    knob.y1 = max(coord_min, knob.y1 - pads[2]);
    knob.y2 = min(coord_max, knob.y2 + pads[3]);

    return draw_part(layer, knob, Part::Knob);
}

} // namespace lacon
