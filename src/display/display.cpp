/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/core/lv_refr.c (lv_inv_area, lv_refr_join_area, lv_obj_redraw, direct/partial refresh, get_max_row, refr_area/flush). */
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

#include "display.hpp"
#include "core/object.hpp"

namespace lacon {

Display::Display(Object &root, DrawBuffer &buffer, DisplayOutput &output) noexcept
    : buffer_(buffer), output_(output) {
    Layer layer(buffer);

    if (!layer.valid() || root.parent_ || root.display_)
        return;

    bounds_ = layer.bounds();
    attach_root(root);
}

Display::Display(Object &root, DrawBuffer &buffer, DisplayOutput &output, Size screen_size) noexcept
    : buffer_(buffer), output_(output), partial_(true) {
    Layer layer(buffer);

    if (!layer.valid() || root.parent_ || root.display_ || screen_size.width <= 0 ||
        screen_size.height <= 0 || screen_size.width > coord_max || screen_size.height > coord_max ||
        uint64_t(screen_size.width) * bytes_per_pixel(buffer.format()) > buffer.capacity())
        return;

    bounds_ = Area::from_position_size({}, screen_size);
    attach_root(root);
}

void Display::attach_root(Object &root) noexcept {
    root_ = &root;
    root.display_ = this;
    invalidate();
}

Display::~Display() noexcept {
    if (root_)
        root_->display_ = nullptr;
}

void Display::detach_root() noexcept {
    root_->display_ = nullptr;
    root_ = nullptr;
    invalidate();
}

bool Display::pending() const noexcept {
    return dirty_count_ != 0 || (root_ && root_->layout_dirty_);
}

void Display::invalidate() noexcept {
    if (root_)
        root_->mark_layout_dirty();
    if (!valid())
        return;

    dirty_[0] = bounds_;
    dirty_count_ = 1;
}

bool Display::invalidate(const Area &area) noexcept {
    Area clipped;

    if (!valid() || !bounds_.intersect(area, clipped))
        return false;

    for (unsigned i = 0; i < dirty_count_; ++i) {
        if (dirty_[i].contains(clipped))
            return true;
    }

    if (dirty_count_ == dirty_capacity) {
        invalidate();
    } else {
        dirty_[dirty_count_++] = clipped;
    }

    return true;
}

bool Display::draw_tree(const Object &object, Layer &layer, const Area &clip) noexcept {
    Area object_clip;

    if (object.hidden_ || !clip.intersect(object.draw_bounds(), object_clip))
        return true;

    if (object.draw_opacity() <= 2)
        return true;

    layer.set_clip(object_clip);
    if (!object.on_draw(layer))
        return false;

    // LVGL's default overflow-hidden branch. Later siblings cover earlier ones.
    Area child_clip;

    if (clip.intersect(object.coords_, child_clip)) {
        for (const Object *child = object.first_child_; child; child = child->next_sibling_) {
            if (!draw_tree(*child, layer, child_clip))
                return false;
        }
    }

    if (!layer.set_clip(object_clip))
        return false;
    if (object.style_value(StyleProperty::BorderPost).number && !object.draw_border(layer))
        return false;
    return object.draw_scrollbars(layer);
}

bool Display::render_area(const Area &area, DrawBuffer &buffer, Point origin) noexcept {
    Layer layer(buffer, origin);
    bool  success = layer.set_clip(area) && layer.fill(area, { Color {}, 255 });

    if (success && root_)
        success = draw_tree(*root_, layer, area);
    if (success)
        success = render_software(layer);
    if (success)
        success = output_.flush(area, buffer, origin);

    return success;
}

bool Display::refresh() noexcept {
    if (!valid() || refreshing_)
        return false;

    if (root_ && !root_->update_layout())
        return false;

    if (!dirty_count_)
        return true;

    Area           areas[dirty_capacity];
    bool           joined[dirty_capacity] = {};
    const unsigned count = dirty_count_;

    for (unsigned i = 0; i < count; ++i)
        areas[i] = dirty_[i];

    // lv_refr_join_area: overlapping rectangles merge only if total work shrinks.
    for (unsigned into = 0; into < count; ++into) {
        if (joined[into])
            continue;

        for (unsigned from = 0; from < count; ++from) {
            if (from == into || joined[from] || !areas[into].intersects(areas[from]))
                continue;

            const Area combined = areas[into].joined(areas[from]);

            if (combined.pixel_count() < areas[into].pixel_count() + areas[from].pixel_count()) {
                areas[into] = combined;
                joined[from] = true;
            }
        }
    }

    dirty_count_ = 0;
    refreshing_ = true;

    for (unsigned i = 0; i < count; ++i) {
        if (joined[i])
            continue;

        bool success = true;

        if (!partial_) {
            success = render_area(areas[i], buffer_, {});
        } else {
            // LVGL get_max_row/refr_area: fit full dirty-width rows in capacity.
            const size_t stride = size_t(areas[i].width()) * bytes_per_pixel(buffer_.format());
            const size_t max_rows = buffer_.capacity() / stride;

            for (int32_t y = areas[i].y1; y <= areas[i].y2 && success;) {
                const size_t   remaining = size_t(areas[i].y2 - y) + 1;
                const uint32_t rows = uint32_t(max_rows < remaining ? max_rows : remaining);
                const Area     part { areas[i].x1, y, areas[i].x2, y + int32_t(rows) - 1 };
                DrawBuffer     view;

                success = view.attach(buffer_.data(), buffer_.capacity(), uint32_t(part.width()), rows, buffer_.format(), stride) &&
                          render_area(part, view, { part.x1, part.y1 });
                y += int32_t(rows);
            }
        }

        if (!success) {
            refreshing_ = false;
            invalidate();
            return false;
        }
    }

    refreshing_ = false;
    return true;
}

} // namespace lacon
