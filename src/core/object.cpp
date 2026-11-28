/* Geometry adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/core/lv_obj_pos.c (move_to, move_children_by, refr_size, get_x/y),
 * src/core/lv_obj.c (initial empty coordinates),
 * src/core/lv_obj_tree.c (reset input references on destruction). */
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
#include "input/pointer_input.hpp"
#include "display/display.hpp"

namespace lacon {

Object::Object(Object *parent) noexcept
    : parent_(parent), first_child_(nullptr), last_child_(nullptr),
      previous_sibling_(nullptr), next_sibling_(nullptr), event_list_(nullptr) {
    if (!parent_) {
        return;
    }

    coords_ = Area::from_position_size(parent_->absolute_position(), { 0, 0 });
    previous_sibling_ = parent_->last_child_;
    if (previous_sibling_) {
        previous_sibling_->next_sibling_ = this;
    } else {
        parent_->first_child_ = this;
    }
    parent_->last_child_ = this;
    mark_layout_dirty();

    const int64_t x = int64_t(parent_->coords_.x1) + parent_->style_value(StyleProperty::PadLeft).number - parent_->scroll_.x;
    const int64_t y = int64_t(parent_->coords_.y1) + parent_->style_value(StyleProperty::PadTop).number - parent_->scroll_.y;

    if (x >= coord_min && x <= coord_max && y >= coord_min && y <= coord_max)
        apply_position(int32_t(x), int32_t(y));
}

Object::~Object() noexcept {
    ObjectDestructionObserver *observer = destruction_observer_;

    destruction_observer_ = nullptr;
    if (observer)
        observer->object_destroyed();

    PointerInput::object_deleted(this);
    invalidate();
    if (display_)
        display_->detach_root();

    Event::mark_deleted(this);
    release_event_handlers();

    if (parent_) {
        unlink_from_siblings();
        parent_ = nullptr;
    }

    while (first_child_) {
        delete first_child_;
    }

    release_styles();
}

bool Object::observe_destruction(ObjectDestructionObserver &observer) noexcept {
    if (destruction_observer_ && destruction_observer_ != &observer)
        return false;

    destruction_observer_ = &observer;
    return true;
}

void Object::unobserve_destruction(ObjectDestructionObserver &observer) noexcept {
    if (destruction_observer_ == &observer)
        destruction_observer_ = nullptr;
}

Object *Object::parent() noexcept {
    return parent_;
}

const Object *Object::parent() const noexcept {
    return parent_;
}

Object *Object::first_child() noexcept {
    return first_child_;
}

const Object *Object::first_child() const noexcept {
    return first_child_;
}

Object *Object::last_child() noexcept {
    return last_child_;
}

const Object *Object::last_child() const noexcept {
    return last_child_;
}

Object *Object::next_sibling() noexcept {
    return next_sibling_;
}

const Object *Object::next_sibling() const noexcept {
    return next_sibling_;
}

Object *Object::previous_sibling() noexcept {
    return previous_sibling_;
}

const Object *Object::previous_sibling() const noexcept {
    return previous_sibling_;
}

void Object::unlink_from_siblings() noexcept {
    if (previous_sibling_) {
        previous_sibling_->next_sibling_ = next_sibling_;
    } else {
        parent_->first_child_ = next_sibling_;
    }

    if (next_sibling_) {
        next_sibling_->previous_sibling_ = previous_sibling_;
    } else {
        parent_->last_child_ = previous_sibling_;
    }

    previous_sibling_ = nullptr;
    next_sibling_ = nullptr;
}

bool Object::move_before(Object *sibling) noexcept {
    if (!parent_) {
        return false;
    }

    if (sibling && sibling->parent_ != parent_) {
        return false;
    }

    if (sibling == this || sibling == next_sibling_) {
        return true;
    }

    invalidate();
    unlink_from_siblings();

    next_sibling_ = sibling;
    previous_sibling_ = sibling ? sibling->previous_sibling_ : parent_->last_child_;
    if (previous_sibling_) {
        previous_sibling_->next_sibling_ = this;
    } else {
        parent_->first_child_ = this;
    }

    if (next_sibling_) {
        next_sibling_->previous_sibling_ = this;
    } else {
        parent_->last_child_ = this;
    }

    return true;
}

bool Object::set_position(int32_t x, int32_t y) noexcept {
    if (x < coord_min || x > coord_max || y < coord_min || y > coord_max) {
        return false;
    }

    if (parent_) {
        const int64_t absolute_x = int64_t(x) + parent_->coords_.x1 + parent_->style_value(StyleProperty::PadLeft).number - parent_->scroll_.x;
        const int64_t absolute_y = int64_t(y) + parent_->coords_.y1 + parent_->style_value(StyleProperty::PadTop).number - parent_->scroll_.y;

        if (absolute_x < coord_min || absolute_x > coord_max || absolute_y < coord_min || absolute_y > coord_max)
            return false;
        x = int32_t(absolute_x);
        y = int32_t(absolute_y);
    }

    return set_absolute_position(x, y);
}

bool Object::set_absolute_position(int32_t x, int32_t y) noexcept {
    if (parent_) {
        const int64_t rx = int64_t(x) - parent_->coords_.x1 - parent_->style_value(StyleProperty::PadLeft).number + parent_->scroll_.x;
        const int64_t ry = int64_t(y) - parent_->coords_.y1 - parent_->style_value(StyleProperty::PadTop).number + parent_->scroll_.y;

        if (rx < coord_min || rx > coord_max || ry < coord_min || ry > coord_max)
            return false;
    }
    if (!apply_position(x, y))
        return false;
    requested_position_ = position();
    mark_layout_dirty();
    return true;
}

bool Object::apply_position(int32_t x, int32_t y) noexcept {
    if (x < coord_min || x > coord_max || y < coord_min || y > coord_max) {
        return false;
    }

    if (parent_) {
        const int32_t relative_x = x - parent_->coords_.x1;
        const int32_t relative_y = y - parent_->coords_.y1;

        if (relative_x < coord_min || relative_x > coord_max ||
            relative_y < coord_min || relative_y > coord_max) {
            return false;
        }
    }

    const int32_t dx = x - coords_.x1;
    const int32_t dy = y - coords_.y1;

    if (dx == 0 && dy == 0) {
        return true;
    }

    if (!can_move_by(dx, dy)) {
        return false;
    }

    invalidate();
    move_by(dx, dy);
    invalidate();
    return true;
}

bool Object::can_move_by(int32_t dx, int32_t dy) const noexcept {
    // Preflight prevents partial subtree changes on a coordinate-range error.
    if (int64_t(coords_.x1) + dx < coord_min || int64_t(coords_.x1) + dx > coord_max ||
        int64_t(coords_.y1) + dy < coord_min || int64_t(coords_.y1) + dy > coord_max ||
        int64_t(coords_.x2) + dx > coord_max || int64_t(coords_.y2) + dy > coord_max) {
        return false;
    }

    for (const Object *child = first_child_; child; child = child->next_sibling_) {
        if (!child->can_move_by(dx, dy)) {
            return false;
        }
    }

    return true;
}

void Object::move_by(int32_t dx, int32_t dy) noexcept {
    // lv_obj_move_to / lv_obj_move_children_by: translate absolute coordinates.
    coords_.move(dx, dy);

    for (Object *child = first_child_; child; child = child->next_sibling_) {
        child->move_by(dx, dy);
    }
}

bool Object::set_size(int32_t width, int32_t height) noexcept {
    if (!apply_size(width, height))
        return false;
    requested_size_ = { width, height };
    mark_layout_dirty();
    return true;
}

bool Object::apply_size(int32_t width, int32_t height) noexcept {
    if (width < 0 || height < 0 || width > coord_max || height > coord_max) {
        return false;
    }

    if (int64_t(coords_.x1) + width - 1 > coord_max ||
        int64_t(coords_.y1) + height - 1 > coord_max) {
        return false;
    }

    // lv_obj_refr_size, without style/layout/RTL/scroll and event dependencies.
    invalidate();
    coords_.set_size({ width, height });
    invalidate();
    return true;
}

Point Object::position() const noexcept {
    if (parent_) {
        const int64_t x = int64_t(coords_.x1) - parent_->coords_.x1 - parent_->style_value(StyleProperty::PadLeft).number + parent_->scroll_.x;
        const int64_t y = int64_t(coords_.y1) - parent_->coords_.y1 - parent_->style_value(StyleProperty::PadTop).number + parent_->scroll_.y;

        // Styles can be temporarily invalid until update_layout rejects them.
        return { int32_t(x < coord_min ? coord_min : x > coord_max ? coord_max
                                                                   : x),
                 int32_t(y < coord_min ? coord_min : y > coord_max ? coord_max
                                                                   : y) };
    }

    return absolute_position();
}

Point Object::absolute_position() const noexcept {
    return { coords_.x1, coords_.y1 };
}

Size Object::size() const noexcept {
    return coords_.size();
}

int32_t Object::width() const noexcept {
    return coords_.width();
}

int32_t Object::height() const noexcept {
    return coords_.height();
}

Area Object::area() const noexcept {
    return coords_;
}

Point Object::local_to_absolute(Point point) const noexcept {
    return { point.x + coords_.x1, point.y + coords_.y1 };
}

Point Object::absolute_to_local(Point point) const noexcept {
    return { point.x - coords_.x1, point.y - coords_.y1 };
}

} // namespace lacon
