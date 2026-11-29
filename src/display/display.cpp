/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/core/lv_refr.c (lv_inv_area, lv_refr_join_area, lv_obj_redraw, direct refresh/flush). */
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

        Layer layer(buffer_);
        bool  success = layer.set_clip(areas[i]) && layer.fill(areas[i], { Color {}, 255 });

        if (success && root_)
            success = draw_tree(*root_, layer, areas[i]);
        if (success)
            success = render_software(layer);
        if (success)
            success = output_.flush(areas[i], buffer_);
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
