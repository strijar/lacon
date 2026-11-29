/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/widgets/slider/lv_slider.c (knob, pointer mapping, drag threshold),
 * src/widgets/bar/lv_bar.c (range, direction, indicator geometry).
 * Single value without animation, RTL, focus groups or observer bindings. */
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

#include "slider.hpp"
#include "core/math.hpp"
#include "draw/draw.hpp"
#include "input/pointer_input.hpp"

namespace lacon {

Slider::Slider(Object *parent) noexcept
    : Object(parent) {
}

Slider::~Slider() noexcept {
    invalidate();
} // Derived extent is still available here.

bool Slider::horizontal() const noexcept {
    return orientation_ == SliderOrientation::Horizontal ||
           (orientation_ == SliderOrientation::Auto && width() >= height());
}

void Slider::set_range(int32_t minimum, int32_t maximum) noexcept {
    minimum_ = min(minimum, maximum);
    maximum_ = max(minimum, maximum);
    reversed_ = minimum > maximum;
    value_ = clamp(value_, minimum_, maximum_);
    invalidate();
}

void Slider::set_value(int32_t value) noexcept {
    value = clamp(value, minimum_, maximum_);

    if (value_ == value)
        return;

    value_ = value;
    invalidate();
}

bool Slider::set_orientation(SliderOrientation orientation) noexcept {
    if (orientation != SliderOrientation::Auto && orientation != SliderOrientation::Horizontal &&
        orientation != SliderOrientation::Vertical)
        return false;

    invalidate();
    orientation_ = orientation;
    invalidate();

    return true;
}

ScrollDirection Slider::scroll_chain_direction() const noexcept {
    return dragging() ? ScrollDirection::None : horizontal() ? ScrollDirection::Vertical
                                                             : ScrollDirection::Horizontal;
}

int32_t Slider::extra_draw_size() const noexcept {
    const int32_t       diameter = horizontal() ? height() : width();
    int32_t             padding = 0;
    const StyleProperty sides[] = { StyleProperty::PadLeft, StyleProperty::PadRight, StyleProperty::PadTop, StyleProperty::PadBottom };

    for (StyleProperty side : sides)
        padding = max(padding, clamp(style_value(side, Part::Knob).number, 0, coord_max));
    return int32_t(min(int32_t(diameter / 2 + 2), coord_max - padding) + padding);
}

bool Slider::track_area(Area &track) const noexcept {
    track = area();

    const int32_t left = style_value(StyleProperty::PadLeft).number;
    const int32_t right = style_value(StyleProperty::PadRight).number;
    const int32_t top = style_value(StyleProperty::PadTop).number;
    const int32_t bottom = style_value(StyleProperty::PadBottom).number;

    if (left < 0 || right < 0 || top < 0 || bottom < 0 ||
        left > coord_max || right > coord_max || top > coord_max || bottom > coord_max)
        return false;

    track.x1 += left;
    track.x2 -= right;
    track.y1 += top;
    track.y2 -= bottom;

    // LVGL's 4-pixel minimum across the indicator, even with excessive padding.

    if (horizontal() && track.height() < 4) {
        track.y1 = area().y1 + height() / 2 - 2;
        track.y2 = track.y1 + 4;
    } else if (!horizontal() && track.width() < 4) {
        track.x1 = area().x1 + width() / 2 - 2;
        track.x2 = track.x1 + 4;
    }

    return true;
}

bool Slider::draw_part(Layer &layer, const Area &bounds, Part part) const noexcept {
    if (bounds.empty())
        return true;

    FillDescriptor   fill;
    BorderDescriptor border;
    const uint8_t    opacity = draw_opacity();

    fill.color = style_value(StyleProperty::BgColor, part).color;
    fill.opacity = uint8_t(clamp(style_value(StyleProperty::BgOpacity, part).number, 0, 255));
    fill.radius = style_value(StyleProperty::Radius, part).number;
    border.color = style_value(StyleProperty::BorderColor, part).color;
    border.width = style_value(StyleProperty::BorderWidth, part).number;
    border.radius = fill.radius;
    border.opacity = uint8_t(clamp(style_value(StyleProperty::BorderOpacity, part).number, 0, 255));
    const int32_t sides = style_value(StyleProperty::BorderSide, part).number;

    if (sides < 0 || (unsigned(sides) & ~15U))
        return false;

    border.sides = BorderSide(sides);

    if (opacity < 253) {
        fill.opacity = uint8_t((uint32_t(fill.opacity) * opacity) >> 8);
        border.opacity = uint8_t((uint32_t(border.opacity) * opacity) >> 8);
    }

    Area background = bounds;

    if (fill.radius && border.width > 1 && border.opacity >= 253) {
        background.x1 += (sides & unsigned(BorderSide::Left)) ? 1 : 0;
        background.x2 -= (sides & unsigned(BorderSide::Right)) ? 1 : 0;
        background.y1 += (sides & unsigned(BorderSide::Top)) ? 1 : 0;
        background.y2 -= (sides & unsigned(BorderSide::Bottom)) ? 1 : 0;
    }

    return (background.empty() || layer.fill(background, fill)) && layer.border(bounds, border);
}

bool Slider::on_draw(Layer &layer) const noexcept {
    if (!Object::on_draw(layer))
        return false;

    if (area().empty())
        return true;

    Area track;

    if (!track_area(track))
        return false;

    if (track.empty())
        return true;

    const bool    hor = horizontal();
    const int32_t length = hor ? track.width() : track.height();
    const int64_t range = int64_t(maximum_) - minimum_;
    const int32_t filled = range ? int32_t(int64_t(length) * (int64_t(value_) - minimum_) / range) : 0;
    Area          indicator = track;
    int32_t       center;

    if (hor) {
        if (reversed_) {
            indicator.x1 = track.x2 - filled + 1;
            center = indicator.x1;
        } else {
            indicator.x2 = track.x1 + filled - 1;
            center = indicator.x2;
        }
    } else {
        if (reversed_) {
            indicator.y2 = track.y1 + filled - 1;
            center = indicator.y2;
        } else {
            indicator.y1 = track.y2 - filled + 1;
            center = indicator.y1;
        }
    }

    // LVGL skips a one-pixel indicator; the knob is still drawn at the endpoint.

    if (filled > 1 && !draw_part(layer, indicator, Part::Indicator))
        return false;

    Area          knob = area();
    const int32_t diameter = hor ? height() : width();

    if (hor) {
        knob.x1 = center - diameter / 2;
        knob.x2 = knob.x1 + diameter - 1;
    } else {
        knob.y1 = center - diameter / 2;
        knob.y2 = knob.y1 + diameter - 1;
    }

    const StyleProperty sides[] = { StyleProperty::PadLeft, StyleProperty::PadRight, StyleProperty::PadTop, StyleProperty::PadBottom };
    int32_t             pads[4];

    for (unsigned i = 0; i < 4; ++i) {
        pads[i] = style_value(sides[i], Part::Knob).number;
        if (pads[i] < 0 || pads[i] > coord_max)
            return false;
    }

    // Clip arithmetic at the supported coordinate domain before task submission.

    knob.x1 = max(coord_min, knob.x1 - pads[0]);
    knob.x2 = min(coord_max, knob.x2 + pads[1]);
    knob.y1 = max(coord_min, knob.y1 - pads[2]);
    knob.y2 = min(coord_max, knob.y2 + pads[3]);
    return draw_part(layer, knob, Part::Knob);
}

void Slider::update_value(Point point) noexcept {
    Area track;

    if (!track_area(track) || track.empty())
        return;

    const bool    hor = horizontal();
    const int32_t length = hor ? track.width() : track.height();

    int64_t       distance = hor ? (reversed_ ? int64_t(track.x2) - point.x : int64_t(point.x) - track.x1)
                                 : (reversed_ ? int64_t(point.y) - track.y1 : int64_t(track.y2) - point.y);
    // Clamp before multiplication to keep the full int32 value range safe.

    if (distance < 0)
        distance = 0;
    if (distance > length)
        distance = length;

    const int64_t range = int64_t(maximum_) - minimum_;
    const int32_t next = int32_t(minimum_ + (distance * range + length / 2) / length);

    if (next == value_)
        return;

    set_value(next);
    send_event(EventCode::ValueChanged); // May delete this. Return without accessing members.
}

void Slider::on_event(Event &event) noexcept {
    Object::on_event(event);

    if (event.stopped())
        return;

    const EventCode code = event.code();

    if (code != EventCode::Pressed && code != EventCode::Pressing && code != EventCode::Released && code != EventCode::PressLost)
        return;

    auto *input = static_cast<PointerInput *>(event.param());

    if (code == EventCode::PressLost) {
        pressing_ = dragging_ = false;
        return;
    }

    if (!input)
        return;

    if (code == EventCode::Pressed) {
        pressed_point_ = input->point();
        pressing_ = true;
        dragging_ = false;
        return;
    }

    if (!pressing_)
        return;

    if (input->scrolling() || (state() & State::Disabled) != State::Default) {
        pressing_ = dragging_ = false;
        return;
    }

    const Point point = input->point();

    if (code == EventCode::Released) {
        pressing_ = dragging_ = false;
        update_value(point);
        return;
    }

    const int64_t offset = horizontal() ? int64_t(point.x) - pressed_point_.x : int64_t(point.y) - pressed_point_.y;

    if (!dragging_ && offset > -PointerInput::drag_limit && offset < PointerInput::drag_limit)
        return;

    dragging_ = true;
    update_value(point);
}

} // namespace lacon
