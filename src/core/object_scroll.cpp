/* Adapted from LVGL src/core/lv_obj_scroll.c (e69930b22c79def511f5985b3028d56d0b7dcf79):
 * child bounds, bounded scroll, raw child translation, readjust and auto scrollbars.
 * LTR containers, synchronous only; no floating children,
 * animations, elastic scrolling or snap. Layout readjust never dispatches events. */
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
#include "draw/draw.hpp"
#include "math.hpp"

namespace lacon {

namespace {

int32_t bounded(int64_t value, int32_t maximum) noexcept {
    return int32_t(value < 0 ? 0 : value > maximum ? maximum
                                                   : value);
}

} // namespace

bool Object::set_scroll_direction(ScrollDirection direction) noexcept {
    if (direction != ScrollDirection::None && direction != ScrollDirection::Horizontal &&
        direction != ScrollDirection::Vertical && direction != ScrollDirection::Both)
        return false;

    if (scroll_direction_ == direction)
        return true;
    scroll_direction_ = direction;
    invalidate();
    return true;
}

Size Object::scroll_extent() const noexcept {
    const Size intrinsic = scroll_content_size();
    int64_t    right = max(0, intrinsic.width - content_width());
    int64_t    bottom = max(0, intrinsic.height - content_height());

    for (const Object *child = first_child_; child; child = child->next_sibling_) {
        if (child->hidden_)
            continue;

        const int64_t x = int64_t(child->coords_.x2) + scroll_.x - coords_.x2 +
                          content_space(BorderSide::Right) + child->style_value(StyleProperty::MarginRight).number;
        const int64_t y = int64_t(child->coords_.y2) + scroll_.y - coords_.y2 +
                          content_space(BorderSide::Bottom) + child->style_value(StyleProperty::MarginBottom).number;
        if (x > right)
            right = x;
        if (y > bottom)
            bottom = y;
    }

    return { bounded(right, coord_max), bounded(bottom, coord_max) };
}

bool Object::apply_scroll(int32_t x, int32_t y) noexcept {
    const int32_t dx = scroll_.x - x;
    const int32_t dy = scroll_.y - y;

    if (!dx && !dy)
        return true;

    for (Object *child = first_child_; child; child = child->next_sibling_) {
        if (!child->can_move_by(dx, dy))
            return false;
    }

    invalidate();
    scroll_ = { x, y };

    for (Object *child = first_child_; child; child = child->next_sibling_)
        child->move_by(dx, dy);

    invalidate();
    return true;
}

bool Object::readjust_scroll_tree(bool &changed) noexcept {
    for (Object *child = first_child_; child; child = child->next_sibling_) {
        if (!child->readjust_scroll_tree(changed))
            return false;
    }

    const Size    extent = scroll_extent();
    const int32_t x = bounded(scroll_.x, extent.width);
    const int32_t y = bounded(scroll_.y, extent.height);

    if (x == scroll_.x && y == scroll_.y)
        return true;

    if (!apply_scroll(x, y))
        return false;
    changed = true;
    return true;
}

bool Object::scroll_to(int32_t x, int32_t y) noexcept {
    if (scroll_dispatching_ || !update_layout())
        return false;

    Size extent = scroll_extent();

    x = bounded(x, extent.width);
    y = bounded(y, extent.height);
    if (x == scroll_.x && y == scroll_.y)
        return true;

    scroll_dispatching_ = true;
    if (!send_event(EventCode::ScrollBegin))
        return false; // this was deleted

    // A callback can change geometry, styles, visibility or children.

    if (!update_layout()) {
        scroll_dispatching_ = false;
        send_event(EventCode::ScrollEnd);
        return false;
    }
    extent = scroll_extent();
    x = bounded(x, extent.width);
    y = bounded(y, extent.height);

    const bool moved = x != scroll_.x || y != scroll_.y;

    if (!apply_scroll(x, y)) {
        scroll_dispatching_ = false;
        send_event(EventCode::ScrollEnd);
        return false;
    }
    if (moved && !send_event(EventCode::Scroll))
        return false;
    scroll_dispatching_ = false;
    return send_event(EventCode::ScrollEnd);
}

bool Object::scroll_by(int32_t dx, int32_t dy) noexcept {
    // LVGL scroll_by delta moves the content, opposite to the visible offset.

    if (scroll_dispatching_ || !update_layout())
        return false;
    return scroll_to(bounded(int64_t(scroll_.x) - dx, coord_max), bounded(int64_t(scroll_.y) - dy, coord_max));
}

bool Object::scroll_step(int32_t dx, int32_t dy) noexcept {
    if (scroll_dispatching_ || !update_layout())
        return false;

    const Size    extent = scroll_extent();
    const int32_t x = bounded(int64_t(scroll_.x) - dx, extent.width);
    const int32_t y = bounded(int64_t(scroll_.y) - dy, extent.height);

    if (x == scroll_.x && y == scroll_.y)
        return true;

    if (!apply_scroll(x, y))
        return false;
    scroll_dispatching_ = true;
    if (!send_event(EventCode::Scroll))
        return false;
    scroll_dispatching_ = false;
    return true;
}

bool Object::draw_scrollbars(Layer &layer) const noexcept {
    // Like LVGL, reject disabled scrolling before looking up scrollbar styles.
    if (scroll_direction_ == ScrollDirection::None)
        return true;

    const int32_t thickness = style_value(StyleProperty::Width, Part::Scrollbar).number;
    const int32_t opacity = style_value(StyleProperty::BgOpacity, Part::Scrollbar).number;

    if (thickness <= 0 || opacity <= 2)
        return true;

    if (thickness > coord_max || thickness > width() || thickness > height())
        return true;

    const int32_t left = style_value(StyleProperty::PadLeft, Part::Scrollbar).number;
    const int32_t right = style_value(StyleProperty::PadRight, Part::Scrollbar).number;
    const int32_t top = style_value(StyleProperty::PadTop, Part::Scrollbar).number;
    const int32_t bottom = style_value(StyleProperty::PadBottom, Part::Scrollbar).number;

    if (left < 0 || right < 0 || top < 0 || bottom < 0 ||
        left > coord_max || right > coord_max || top > coord_max || bottom > coord_max)
        return false;

    const Size     extent = scroll_extent();
    const bool     horizontal = (unsigned(scroll_direction_) & unsigned(ScrollDirection::Horizontal)) && extent.width > 0;
    const bool     vertical = (unsigned(scroll_direction_) & unsigned(ScrollDirection::Vertical)) && extent.height > 0;
    FillDescriptor descriptor;

    if (!background_gradient(descriptor.gradient, Part::Scrollbar, state()))
        return false;

    descriptor.color = style_value(StyleProperty::BgColor, Part::Scrollbar).color;
    descriptor.opacity = uint8_t(clamp(opacity, 0, 255));
    if (draw_opacity() < 253)
        descriptor.opacity = uint8_t((uint32_t(descriptor.opacity) * draw_opacity()) >> 8);

    for (unsigned axis = 0; axis < 2; ++axis) {
        const bool h = axis == 0;

        if (!(h ? horizontal : vertical))
            continue;
        if (h ? int64_t(bottom) + thickness > height() : int64_t(right) + thickness > width())
            continue;

        const int64_t size = h ? width() : height();
        const int64_t range = h ? extent.width : extent.height;
        const int64_t offset = h ? scroll_.x : scroll_.y;
        const int64_t start = h ? left : top;
        const int64_t end = h ? right : bottom;
        const int64_t track = size - start - end - ((h ? vertical : horizontal) ? thickness : 0);

        if (track <= 0)
            continue;
        int64_t length = track * size / (size + range);

        if (length < 10)
            length = 10; // LVGL SCROLLBAR_MIN_SIZE at the default pixel scale.
        if (length > track)
            length = track;
        const int64_t remaining = track - length;
        const int64_t position = remaining - remaining * (range - offset) / range;
        Area          bar;

        if (h) {
            bar = { int32_t(coords_.x1 + start + position), coords_.y2 - bottom - thickness + 1, int32_t(coords_.x1 + start + position + length - 1), coords_.y2 - bottom };
        } else {
            bar = { coords_.x2 - right - thickness + 1, int32_t(coords_.y1 + start + position), coords_.x2 - right, int32_t(coords_.y1 + start + position + length - 1) };
        }
        if (!layer.fill(bar, descriptor))
            return false;
    }

    return true;
}

} // namespace lacon
