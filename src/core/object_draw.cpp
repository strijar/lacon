/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/core/lv_obj_pos.c (invalidation/visibility), lv_obj_draw.c (background descriptor),
 * lv_obj_style.c (lv_obj_get_style_opa_recursive). */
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

#include "object.hpp"
#include "display/display.hpp"
#include "core/math.hpp"

namespace lacon {

Display *Object::display() const noexcept {
    const Object *root = this;

    while (root->parent_)
        root = root->parent_;

    return root->display_;
}

Area Object::draw_bounds() const noexcept {
    Area bounds = coords_;

    if (bounds.empty())
        return bounds;
    const int32_t extra = clamp(extra_draw_size(), 0, coord_max);

    bounds.x1 = max(coord_min, bounds.x1 - extra);
    bounds.y1 = max(coord_min, bounds.y1 - extra);
    bounds.x2 = min(coord_max, bounds.x2 + extra);
    bounds.y2 = min(coord_max, bounds.y2 + extra);
    return bounds;
}

void Object::invalidate() const noexcept {
    const_cast<Object *>(this)->mark_layout_dirty();
    Area          clipped = draw_bounds();
    const Object *object = this;

    while (object) {
        if (object->hidden_ || (object != this && !clipped.intersect(object->coords_, clipped)))
            return;

        if (!object->parent_) {
            if (object->display_)
                object->display_->invalidate(clipped);
            return;
        }
        object = object->parent_;
    }
}

void Object::set_hidden(bool hidden) noexcept {
    if (hidden_ == hidden)
        return;

    invalidate();
    hidden_ = hidden;
    invalidate();
}

uint8_t Object::draw_opacity() const noexcept {
    uint8_t result = 255;

    for (const Object *object = this; object; object = object->parent_) {
        const int32_t opacity = clamp(object->style_value(StyleProperty::Opacity).number, 0, 255);

        if (opacity <= 2)
            return 0;

        if (opacity < 253)
            result = uint8_t((uint32_t(result) * uint32_t(opacity)) >> 8);
    }

    return result <= 2 ? 0 : result;
}

// LVGL lv_obj_get_style_space_*: border occupies content space even if transparent.
int32_t Object::content_space(BorderSide side) const noexcept {
    const int32_t width = style_value(StyleProperty::BorderWidth).number;
    const int32_t sides = style_value(StyleProperty::BorderSide).number;

    if (width < 0 || width > coord_max || sides < 0 || (unsigned(sides) & ~15U))
        return -1;
    const StyleProperty property = side == BorderSide::Left ? StyleProperty::PadLeft : side == BorderSide::Right ? StyleProperty::PadRight
                                                                                   : side == BorderSide::Top     ? StyleProperty::PadTop
                                                                                                                 : StyleProperty::PadBottom;
    const int32_t       padding = style_value(property).number;
    const int64_t       result = int64_t(padding) + ((unsigned(sides) & unsigned(side)) ? width : 0);

    return padding < 0 || result > coord_max ? -1 : int32_t(result);
}

bool Object::draw_border(Layer &layer) const noexcept {
    BorderDescriptor descriptor;

    descriptor.width = style_value(StyleProperty::BorderWidth).number;
    descriptor.radius = style_value(StyleProperty::Radius).number;

    const int32_t sides = style_value(StyleProperty::BorderSide).number;

    if (sides < 0 || (unsigned(sides) & ~15U))
        return false;

    descriptor.sides = BorderSide(sides);

    // LVGL skips border appearance lookup at zero width. Keep Layer validation.
    if (!descriptor.width)
        return area().empty() || layer.border(coords_, descriptor);

    descriptor.color = style_value(StyleProperty::BorderColor).color;
    descriptor.opacity = uint8_t(clamp(style_value(StyleProperty::BorderOpacity).number, 0, 255));

    const uint8_t opacity = draw_opacity();

    if (opacity < 253)
        descriptor.opacity = uint8_t((uint32_t(descriptor.opacity) * opacity) >> 8);

    return area().empty() || layer.border(coords_, descriptor);
}

// LVGL lv_obj_init_draw_rect_dsc: full descriptor wins; otherwise two stops.
bool Object::background_gradient(Gradient &gradient, Part part, State state) const noexcept {
    const auto *shared = static_cast<const Gradient *>(style_value_for_state(StyleProperty::BgGradient, part, state).pointer);

    if (shared && shared->direction() != GradientDirection::None) {
        gradient = *shared;
        return true;
    }

    const int32_t direction = style_value_for_state(StyleProperty::BgGradientDirection, part, state).number;

    gradient.disable();
    gradient.clear_stops();

    if (direction == int32_t(GradientDirection::None))
        return true;

    if (direction == int32_t(GradientDirection::Horizontal))
        gradient.set_horizontal();
    else if (direction == int32_t(GradientDirection::Vertical))
        gradient.set_vertical();
    else
        return false; // Complex geometry requires a full Gradient descriptor.

    return gradient.add_stop(uint8_t(clamp(style_value_for_state(StyleProperty::BgMainStop, part, state).number, 0, 255)), style_value_for_state(StyleProperty::BgColor, part, state).color, uint8_t(clamp(style_value_for_state(StyleProperty::BgMainOpacity, part, state).number, 0, 255))) &&
           gradient.add_stop(uint8_t(clamp(style_value_for_state(StyleProperty::BgGradientStop, part, state).number, 0, 255)), style_value_for_state(StyleProperty::BgGradientColor, part, state).color, uint8_t(clamp(style_value_for_state(StyleProperty::BgGradientOpacity, part, state).number, 0, 255)));
}

bool Object::draw_part(Layer &layer, const Area &bounds, Part part) const noexcept {
    if (bounds.empty())
        return true;

    FillDescriptor   fill;
    BorderDescriptor border;
    const uint8_t    opacity = draw_opacity();

    if (!background_gradient(fill.gradient, part, state()))
        return false;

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

bool Object::on_draw(Layer &layer) const noexcept {
    FillDescriptor descriptor;
    const uint8_t  opacity = draw_opacity();

    if (!background_gradient(descriptor.gradient, Part::Main, state()))
        return false;

    descriptor.color = style_value(StyleProperty::BgColor).color;
    descriptor.opacity = uint8_t(clamp(style_value(StyleProperty::BgOpacity).number, 0, 255));
    descriptor.radius = style_value(StyleProperty::Radius).number;
    if (opacity < 253)
        descriptor.opacity = uint8_t((uint32_t(descriptor.opacity) * opacity) >> 8);

    Area background = coords_;

    // LVGL lv_draw_rect: inset opaque-border background by one pixel to avoid
    // two overlapping AA edges creating a colored fringe at rounded corners.

    if (descriptor.radius && opacity >= 253 && style_value(StyleProperty::BorderWidth).number > 1 &&
        style_value(StyleProperty::BorderOpacity).number >= 253) {
        const unsigned sides = unsigned(style_value(StyleProperty::BorderSide).number);

        background.x1 += (sides & unsigned(BorderSide::Left)) ? 1 : 0;
        background.x2 -= (sides & unsigned(BorderSide::Right)) ? 1 : 0;
        background.y1 += (sides & unsigned(BorderSide::Top)) ? 1 : 0;
        background.y2 -= (sides & unsigned(BorderSide::Bottom)) ? 1 : 0;
    }
    if (!background.empty() && !layer.fill(background, descriptor))
        return false;
    return style_value(StyleProperty::BorderPost).number != 0 || draw_border(layer);
}

} // namespace lacon
