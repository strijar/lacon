/* Adapted from LVGL src/core/lv_obj_pos.c: child-first layout refresh,
 * dynamic dimensions, intrinsic/child content bounds and percentage cycles.
 * Reference: e69930b22c79def511f5985b3028d56d0b7dcf79. */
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
#include "math.hpp"

namespace lacon {

static int32_t pixel_clamp(int64_t value) noexcept {
    return int32_t(value < 0 ? 0 : value > coord_max ? coord_max
                                                     : value);
}

bool Object::set_width(int32_t value) noexcept {
    if (value != size_content && !is_percent(value) && (value < 0 || value > coord_max))
        return false;
    return set_local_style(StyleProperty::Width, value);
}

bool Object::set_height(int32_t value) noexcept {
    if (value != size_content && !is_percent(value) && (value < 0 || value > coord_max))
        return false;
    return set_local_style(StyleProperty::Height, value);
}

bool Object::set_layout(Layout layout) noexcept {
    if (layout != Layout::None && layout != Layout::Flex && layout != Layout::Grid)
        return false;
    return set_local_style(StyleProperty::Layout, int32_t(layout));
}

bool Object::set_flex_flow(FlexFlow flow) noexcept {
    if ((unsigned(flow) & ~13U) != 0)
        return false;
    // Like LVGL, setters are independent. If enabling layout fails, the flow
    // remains set; the caller can retry. No partially allocated Style entries.
    return set_local_style(StyleProperty::FlexFlow, int32_t(flow)) && set_layout(Layout::Flex);
}

bool Object::set_flex_grow(uint8_t grow) noexcept {
    return set_local_style(StyleProperty::FlexGrow, int32_t(grow));
}

void Object::set_ignore_layout(bool ignore) noexcept {
    if (ignore_layout_ == ignore)
        return;
    ignore_layout_ = ignore;
    invalidate();
}

void Object::mark_layout_dirty() noexcept {
    Object *root = this;

    while (root->parent_)
        root = root->parent_;
    if (!root->layout_running_)
        root->layout_dirty_ = true;
}

int32_t Object::content_width() const noexcept {
    return pixel_clamp(int64_t(width()) - content_space(BorderSide::Left) - content_space(BorderSide::Right));
}

int32_t Object::content_height() const noexcept {
    return pixel_clamp(int64_t(height()) - content_space(BorderSide::Top) - content_space(BorderSide::Bottom));
}

int32_t Object::dimension_spec(bool horizontal) const noexcept {
    StyleValue value;

    if (find_style_value(horizontal ? StyleProperty::Width : StyleProperty::Height, value))
        return value.number;
    return horizontal ? requested_size_.width : requested_size_.height;
}

bool Object::flex_managed(bool horizontal) const noexcept {
    return parent_ && !hidden_ && !ignore_layout_ &&
           parent_->style_value(StyleProperty::Layout).number == int32_t(Layout::Flex) &&
           ((parent_->style_value(StyleProperty::FlexFlow).number & 1) == 0) == horizontal &&
           style_value(StyleProperty::FlexGrow).number > 0;
}

bool Object::measure_content(int32_t, Size &result) const noexcept {
    result = {};
    return true;
}

bool Object::layout_content(bool horizontal, int32_t &result) const noexcept {
    const int32_t start = content_space(horizontal ? BorderSide::Left : BorderSide::Top);
    const int32_t end = content_space(horizontal ? BorderSide::Right : BorderSide::Bottom);
    const bool    main_flex = style_value(StyleProperty::Layout).number == int32_t(Layout::Flex) &&
                           ((style_value(StyleProperty::FlexFlow).number & 1) == 0) == horizontal;
    const int32_t gap = style_value(horizontal ? StyleProperty::PadColumn : StyleProperty::PadRow).number;
    Size          intrinsic;

    if (!measure_content(horizontal ? coord_max : content_width(), intrinsic))
        return false;

    int64_t children = 0;
    bool    any = false;

    for (const Object *child = first_child_; child; child = child->next_sibling_) {
        // LVGL excludes percentage-dependent children from a content parent.
        if (child->hidden_ || (horizontal ? child->width_percent_ : child->height_percent_))
            continue;
        if (main_flex && child->ignore_layout_)
            continue;

        int32_t       extent = horizontal ? child->width() : child->height();
        const int32_t margin_end = child->style_value(horizontal ? StyleProperty::MarginRight : StyleProperty::MarginBottom).number;

        if (main_flex) {
            if (child->style_value(StyleProperty::FlexGrow).number > 0 &&
                !child->layout_length(child->style_value(horizontal ? StyleProperty::MinWidth : StyleProperty::MinHeight).number, horizontal, extent))
                return false;

            const int32_t margin_start = child->style_value(horizontal ? StyleProperty::MarginLeft : StyleProperty::MarginTop).number;

            children += int64_t(extent) + margin_start + margin_end + (any ? gap : 0);
        } else {
            const int64_t position = horizontal ? int64_t(child->coords_.x1) - coords_.x1 - start + scroll_.x
                                                : int64_t(child->coords_.y1) - coords_.y1 - start + scroll_.y;
            const int64_t edge = position + extent + margin_end;

            if (edge > children)
                children = edge;
        }
        any = true;
        if (children > coord_max)
            return false;
    }

    const int64_t own = horizontal ? intrinsic.width : intrinsic.height;
    const int64_t required = (children > own ? children : own) + start + end;

    if (required < 0 || required > coord_max)
        return false;
    result = int32_t(required);
    return true;
}

bool Object::layout_length(int32_t value, bool horizontal, int32_t &result) const noexcept {
    if (value == size_content)
        return layout_content(horizontal, result);

    int64_t length = value;

    if (is_percent(value)) {
        if (!parent_)
            return false;

        const int32_t reference = horizontal ? parent_->content_width() : parent_->content_height();

        length = int64_t(percent_value(value)) * reference / 100;
        length -= style_value(horizontal ? StyleProperty::MarginLeft : StyleProperty::MarginTop).number;
        length -= style_value(horizontal ? StyleProperty::MarginRight : StyleProperty::MarginBottom).number;
        if (length < 0)
            length = 0;
    }
    if (length < 0 || length > coord_max)
        return false;
    result = int32_t(length);
    return true;
}

bool Object::layout_pass(bool &changed) noexcept {
    // LVGL layout_update_core: children, size/position, then container layout.
    for (Object *child = first_child_; child; child = child->next_sibling_) {
        if (!child->layout_pass(changed))
            return false;
    }

    const StyleProperty spacing[] = { StyleProperty::BorderWidth, StyleProperty::Radius, StyleProperty::PadLeft, StyleProperty::PadRight, StyleProperty::PadTop, StyleProperty::PadBottom, StyleProperty::PadRow, StyleProperty::PadColumn, StyleProperty::MarginLeft, StyleProperty::MarginRight, StyleProperty::MarginTop, StyleProperty::MarginBottom };

    for (StyleProperty property : spacing) {
        const int32_t value = style_value(property).number;

        if (value < 0 || value > coord_max)
            return false;
    }

    const BorderSide sides[] = { BorderSide::Left, BorderSide::Right, BorderSide::Top, BorderSide::Bottom };
    for (BorderSide side : sides) {
        if (content_space(side) < 0)
            return false;
    }

    const int32_t layout = style_value(StyleProperty::Layout).number;

    if (layout < 0 || layout > int32_t(Layout::Grid))
        return false;

    int32_t dimensions[2] = { width(), height() };

    for (unsigned axis = 0; axis < 2; ++axis) {
        const bool horizontal = axis == 0;
        bool      &dependent = horizontal ? width_percent_ : height_percent_;

        if (flex_managed(horizontal) || grid_managed(horizontal)) {
            dependent = false;
            continue;
        }

        const int32_t spec = dimension_spec(horizontal);
        const int32_t min_spec = style_value(horizontal ? StyleProperty::MinWidth : StyleProperty::MinHeight).number;
        const int32_t max_spec = style_value(horizontal ? StyleProperty::MaxWidth : StyleProperty::MaxHeight).number;
        int32_t       minimum, maximum, value;

        if (!layout_length(spec, horizontal, value) || !layout_length(min_spec, horizontal, minimum) ||
            !layout_length(max_spec, horizontal, maximum) || minimum > maximum)
            return false;
        dimensions[axis] = clamp(value, minimum, maximum);

        const int32_t effective = dimensions[axis] == minimum ? min_spec : dimensions[axis] == maximum ? max_spec
                                                                                                       : spec;

        dependent = is_percent(effective);
        // Resolve width before measuring wrapped intrinsic height.
        if (horizontal && dimensions[0] != width()) {
            if (!apply_size(dimensions[0], height()))
                return false;
            changed = true;
        }
    }
    if (dimensions[1] != height()) {
        if (!apply_size(width(), dimensions[1]))
            return false;
        changed = true;
    }

    const bool positioned = parent_ && !hidden_ && !ignore_layout_ &&
                            (parent_->style_value(StyleProperty::Layout).number == int32_t(Layout::Flex) || grid_item());

    if (!positioned) {
        StyleValue    value;
        const int32_t x = find_style_value(StyleProperty::X, value) ? value.number : requested_position_.x;
        const int32_t y = find_style_value(StyleProperty::Y, value) ? value.number : requested_position_.y;

        if (x < coord_min || x > coord_max || y < coord_min || y > coord_max)
            return false;

        const int64_t absolute_x = int64_t(x) + (parent_ ? int64_t(parent_->coords_.x1) + parent_->content_space(BorderSide::Left) - parent_->scroll_.x : 0);
        const int64_t absolute_y = int64_t(y) + (parent_ ? int64_t(parent_->coords_.y1) + parent_->content_space(BorderSide::Top) - parent_->scroll_.y : 0);

        if (absolute_x < coord_min || absolute_x > coord_max || absolute_y < coord_min || absolute_y > coord_max)
            return false;
        if (absolute_x != coords_.x1 || absolute_y != coords_.y1) {
            if (!apply_position(int32_t(absolute_x), int32_t(absolute_y)))
                return false;
            changed = true;
        }
    }
    if (layout == int32_t(Layout::Grid))
        return layout_grid(changed);
    return layout != int32_t(Layout::Flex) || layout_flex(changed);
}

bool Object::update_layout() noexcept {
    Object *root = this;

    while (root->parent_)
        root = root->parent_;
    if (root->layout_running_)
        return false;
    if (!root->layout_dirty_)
        return true;
    root->layout_running_ = true;

    bool success = false;

    for (unsigned pass = 0; pass < 64; ++pass) {
        bool changed = false;

        if (!root->layout_pass(changed))
            break;
        if (!changed && !root->readjust_scroll_tree(changed))
            break;
        if (!changed) {
            success = true;
            break;
        }
    }
    root->layout_running_ = false;
    root->layout_dirty_ = !success;
    return success;
}

} // namespace lacon
