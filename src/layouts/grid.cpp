/* Adapted from LVGL src/layouts/grid/lv_grid.c/.h:
 * calc_cols/rows, item_repos and grid_align.
 * Reference: e69930b22c79def511f5985b3028d56d0b7dcf79.
 * Sibling traversal, checked arithmetic and RAII scratch arrays replace C storage.
 * No subgrid, RTL, scrolling, translate or layout events. */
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

#include "core/object.hpp"
#include <cstddef>
#include <new>

namespace lacon {

namespace {

int32_t number(const Object &object, StyleProperty property) noexcept {
    return object.style_value(property).number;
}

bool included(const Object &object) noexcept {
    return !object.hidden() && !object.ignore_layout();
}

// The caller guarantees a readable sentinel, just as for LVGL templates.
// Numeric validation does not make a dangling/unterminated array safe.

bool count_tracks(const int32_t *values, size_t &count) noexcept {
    count = 0;

    if (!values)
        return false;

    while (values[count] != grid_template_last) {
        const int32_t value = values[count];

        if (value < 0 || value > grid_template_last || value == grid_template_last - 100)
            return false;
        ++count;
    }

    return count != 0;
}

struct Track {
    int32_t size = 0;
    int32_t position = 0;
};

// Local calculation only; no per-Object cache or second layout state.

struct Axis {
    Track *tracks = nullptr;
    size_t count = 0;

    ~Axis() noexcept {
        delete[] tracks;
    }

    Axis() noexcept = default;
    Axis(const Axis &) = delete;
    Axis &operator=(const Axis &) = delete;
};

bool calculate_axis(const Object &container, bool horizontal, bool automatic, Axis &axis) noexcept {
    const StyleProperty descriptor = horizontal ? StyleProperty::GridColumnDescriptor : StyleProperty::GridRowDescriptor;
    const auto         *values = static_cast<const int32_t *>(container.style_value(descriptor).pointer);

    if (!count_tracks(values, axis.count) || axis.count > size_t(coord_max) || axis.count > size_t(-1) / sizeof(Track))
        return false;

    axis.tracks = new (std::nothrow) Track[axis.count];
    if (!axis.tracks)
        return false;

    int64_t             used = 0;
    int64_t             fractions = 0;
    const StyleProperty position_property = horizontal ? StyleProperty::GridCellColumnPosition : StyleProperty::GridCellRowPosition;
    const StyleProperty span_property = horizontal ? StyleProperty::GridCellColumnSpan : StyleProperty::GridCellRowSpan;

    for (size_t i = 0; i < axis.count; ++i) {
        const int32_t value = values[i];

        if (value > grid_template_last - 100) {
            fractions += value - (grid_template_last - 100);
        } else if (value == grid_content) {
            // LVGL CONTENT uses only single-track, visible layout children.

            for (const Object *child = container.first_child(); child; child = child->next_sibling()) {
                if (!included(*child) || number(*child, span_property) != 1 || number(*child, position_property) != int32_t(i))
                    continue;

                const int32_t extent = horizontal ? child->width() : child->height();

                if (extent > axis.tracks[i].size)
                    axis.tracks[i].size = extent;
            }

            used += axis.tracks[i].size;
        } else {
            axis.tracks[i].size = value;
            used += value;
        }
    }

    int64_t       gap = number(container, horizontal ? StyleProperty::PadColumn : StyleProperty::PadRow);
    const int64_t available = horizontal ? container.content_width() : container.content_height();
    int64_t       remaining = available - used - gap * int64_t(axis.count - 1);

    if (remaining < 0)
        remaining = 0;

    for (size_t i = 0; i < axis.count && fractions; ++i) {
        if (values[i] <= grid_template_last - 100)
            continue;

        const int32_t fraction = values[i] - (grid_template_last - 100);

        // LVGL rounds the share and subtracts both used space and weight.

        const int64_t extent = (remaining * fraction + fractions / 2) / fractions;

        axis.tracks[i].size = int32_t(extent);
        remaining -= extent;
        fractions -= fraction;
    }

    int32_t alignment = number(container, horizontal ? StyleProperty::GridColumnAlign : StyleProperty::GridRowAlign);

    if (alignment < 0 || alignment > int32_t(GridAlign::SpaceBetween) || alignment == int32_t(GridAlign::Stretch))
        return false;

    int64_t position = 0;

    if (!automatic) {
        if (alignment >= int32_t(GridAlign::SpaceEvenly)) {
            gap = 0;
            if (axis.count == 1)
                alignment = int32_t(GridAlign::Center);
        }

        int64_t total = gap * int64_t(axis.count - 1);

        for (size_t i = 0; i < axis.count; ++i)
            total += axis.tracks[i].size;

        const int64_t free = available - total;

        switch (GridAlign(alignment)) {
            case GridAlign::Center:
                position = free / 2;
                break;

            case GridAlign::End:
                position = free;
                break;

            case GridAlign::SpaceBetween:
                gap = free / int64_t(axis.count - 1);
                break;

            case GridAlign::SpaceAround:
                gap = free / int64_t(axis.count);
                position = gap / 2;
                break;

            case GridAlign::SpaceEvenly:
                gap = free / int64_t(axis.count + 1);
                position = gap;
                break;

            default:
                break;
        }
    }

    for (size_t i = 0; i < axis.count; ++i) {
        if (position < coord_min || position > coord_max || position + axis.tracks[i].size > coord_max)
            return false;
        axis.tracks[i].position = int32_t(position);
        position += axis.tracks[i].size + gap;
    }

    return true;
}

bool place_axis(const Object &child, bool horizontal, const Axis &axis, int32_t &position, int32_t &extent) noexcept {
    const int32_t index = number(child, horizontal ? StyleProperty::GridCellColumnPosition : StyleProperty::GridCellRowPosition);
    const int32_t span = number(child, horizontal ? StyleProperty::GridCellColumnSpan : StyleProperty::GridCellRowSpan);
    const int32_t alignment = number(child, horizontal ? StyleProperty::GridCellXAlign : StyleProperty::GridCellYAlign);

    if (index < 0 || span <= 0 || size_t(index) >= axis.count || size_t(span) > axis.count - size_t(index) ||
        alignment < 0 || alignment > int32_t(GridAlign::Stretch))
        return false;

    const Track  &first = axis.tracks[index];
    const Track  &last = axis.tracks[size_t(index) + size_t(span) - 1];
    const int64_t cell_size = int64_t(last.position) + last.size - first.position;
    const int32_t before = number(child, horizontal ? StyleProperty::MarginLeft : StyleProperty::MarginTop);
    const int32_t after = number(child, horizontal ? StyleProperty::MarginRight : StyleProperty::MarginBottom);
    int64_t       offset = before;

    switch (GridAlign(alignment)) {
        case GridAlign::Stretch: {
            const int64_t stretched = cell_size - before - after;

            // Lacon permits empty geometry, never negative sizes.

            if (stretched > coord_max)
                return false;
            extent = stretched < 0 ? 0 : int32_t(stretched);
            break;
        }

        case GridAlign::Center:
            offset = (cell_size - extent) / 2 + (before - after) / 2;
            break;

        case GridAlign::End:
            offset = cell_size - extent - after;
            break;

        default:
            break;
    }

    const int64_t result = int64_t(first.position) + offset;

    if (result < coord_min || result > coord_max)
        return false;
    position = int32_t(result);
    return true;
}

} // namespace

bool Object::set_grid_template(const int32_t *columns, const int32_t *rows) noexcept {
    size_t count;

    if (!count_tracks(columns, count) || !count_tracks(rows, count))
        return false;
    return set_local_style(StyleProperty::GridColumnDescriptor, columns) &&
           set_local_style(StyleProperty::GridRowDescriptor, rows) && set_layout(Layout::Grid);
}

bool Object::set_grid_cell(GridAlign x_align, int32_t column, int32_t column_span, GridAlign y_align, int32_t row, int32_t row_span) noexcept {
    if (unsigned(x_align) > unsigned(GridAlign::Stretch) || unsigned(y_align) > unsigned(GridAlign::Stretch) ||
        column < 0 || row < 0 || column_span < 0 || row_span < 0)
        return false;
    return set_local_style(StyleProperty::GridCellColumnPosition, column) &&
           set_local_style(StyleProperty::GridCellColumnSpan, column_span) &&
           set_local_style(StyleProperty::GridCellXAlign, int32_t(x_align)) &&
           set_local_style(StyleProperty::GridCellRowPosition, row) &&
           set_local_style(StyleProperty::GridCellRowSpan, row_span) &&
           set_local_style(StyleProperty::GridCellYAlign, int32_t(y_align));
}

bool Object::grid_item() const noexcept {
    return parent_ && !hidden_ && !ignore_layout_ &&
           parent_->style_value(StyleProperty::Layout).number == int32_t(Layout::Grid) &&
           style_value(StyleProperty::GridCellColumnSpan).number != 0 &&
           style_value(StyleProperty::GridCellRowSpan).number != 0;
}

bool Object::grid_managed(bool horizontal) const noexcept {
    return grid_item() && style_value(horizontal ? StyleProperty::GridCellXAlign : StyleProperty::GridCellYAlign).number == int32_t(GridAlign::Stretch);
}

bool Object::layout_grid(bool &changed) noexcept {
    Axis columns, rows;

    if (!calculate_axis(*this, false, dimension_spec(false) == size_content && !flex_managed(false) && !grid_managed(false), rows) ||
        !calculate_axis(*this, true, dimension_spec(true) == size_content && !flex_managed(true) && !grid_managed(true), columns))
        return false;

    for (Object *child = first_child_; child; child = child->next_sibling_) {
        if (!child->grid_item())
            continue;

        int32_t x, y, w = child->width(), h = child->height();

        if (!place_axis(*child, true, columns, x, w) || !place_axis(*child, false, rows, y, h))
            return false;

        const int64_t absolute_x = int64_t(coords_.x1) + number(*this, StyleProperty::PadLeft) - scroll_.x + x;
        const int64_t absolute_y = int64_t(coords_.y1) + number(*this, StyleProperty::PadTop) - scroll_.y + y;

        if (absolute_x < coord_min || absolute_x > coord_max || absolute_y < coord_min || absolute_y > coord_max)
            return false;

        if (w != child->width() || h != child->height()) {
            if (!child->apply_size(w, h))
                return false;
            changed = true;
        }

        if (absolute_x != child->coords_.x1 || absolute_y != child->coords_.y1) {
            if (!child->apply_position(int32_t(absolute_x), int32_t(absolute_y)))
                return false;
            changed = true;
        }
    }

    return true;
}

} // namespace lacon
