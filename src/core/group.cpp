/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/core/lv_group.c, src/core/lv_obj_scroll.c (focus, ordered traversal, scroll into view). */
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

#include "group.hpp"
#include "object.hpp"
#include "math.hpp"
#include "input/keyboard_input.hpp"

namespace lacon {

namespace {

void clear_focus(Object &object) noexcept {
    object.set_state(State(uint16_t(object.state()) & ~uint16_t(State::Focused | State::FocusKey | State::Pressed)));
}

}
Group::~Group() noexcept {
    clear();
}

bool Group::eligible(const Object *object) noexcept {
    if (!object || (object->state() & State::Disabled) != State::Default)
        return false;

    for (const Object *node = object; node; node = node->parent())
        if (node->hidden())
            return false;
    return true;
}

bool Group::add(Object &object) noexcept {
    if (object.group_)
        return object.group_ == this;

    object.group_ = this;
    object.group_previous_ = last_;

    if (last_)
        last_->group_next_ = &object;
    else
        first_ = &object;
    last_ = &object;

    return true;
}

bool Group::remove(Object &object) noexcept {
    if (object.group_ != this)
        return false;

    if (keyboard_)
        keyboard_->removed(object);

    if (focused_ == &object) {
        focused_ = nullptr;
        if (!pending_)
            pending_ = object.group_next_ ? object.group_next_ : first_;
        clear_focus(object);
    }

    if (pending_ == &object)
        pending_ = object.group_next_;

    if (object.group_previous_)
        object.group_previous_->group_next_ = object.group_next_;
    else
        first_ = object.group_next_;

    if (object.group_next_)
        object.group_next_->group_previous_ = object.group_previous_;
    else
        last_ = object.group_previous_;

    object.group_ = nullptr;
    object.group_previous_ = object.group_next_ = nullptr;
    return true;
}

void Group::clear() noexcept {
    while (first_)
        remove(*first_);
}

bool Group::focus(Object &object, bool keyboard) noexcept {
    if (changing_ || frozen_ || object.group_ != this || !eligible(&object))
        return false;

    changing_ = true;
    pending_ = &object; // Protected against deletion/removal by remove().

    if (keyboard_)
        keyboard_->cancel();

    if (focused_ != pending_) {
        Object *old = focused_;

        focused_ = nullptr;
        if (old) {
            clear_focus(*old);
            old->send_event(EventCode::Defocused);
        }

    }

    if (!eligible(pending_)) {
        pending_ = nullptr;
        changing_ = false;
        return false;
    }

    focused_ = pending_;
    pending_ = nullptr;
    focused_->set_state(State((uint16_t(focused_->state()) & ~uint16_t(State::FocusKey)) | uint16_t(State::Focused) | (keyboard ? uint16_t(State::FocusKey) : 0)));

    bool alive = focused_->send_event(EventCode::Focused);

    if (alive && focused_)
        alive = reveal();

    changing_ = false;
    return alive && focused_ != nullptr;
}

bool Group::step(bool previous) noexcept {
    if (changing_ || frozen_ || !first_)
        return false;

    Object *candidate = focused_ ? (previous ? focused_->group_previous_ : focused_->group_next_) : pending_ ? pending_ : (previous ? last_ : first_);

    if (!candidate && wrap_)
        candidate = previous ? last_ : first_;

    Object *sentinel = candidate;

    while (candidate) {
        if (eligible(candidate))
            return candidate != focused_ && focus(*candidate);

        candidate = previous ? candidate->group_previous_ : candidate->group_next_;

        if (!candidate && wrap_)
            candidate = previous ? last_ : first_;

        if (candidate == sentinel)
            break;
    }

    return false;
}

bool Group::focus_next() noexcept {
    return step(false);
}

bool Group::focus_previous() noexcept {
    return step(true);
}

bool Group::ensure_focus() noexcept {
    if (eligible(focused_))
        return true;

    if (eligible(pending_))
        return focus(*pending_);

    return focus_next();
}

bool Group::send_key(uint32_t key) noexcept {
    if (!ensure_focus())
        return false;

    return focused_->send_event(EventCode::Key, &key);
}

bool Group::reveal() noexcept {
    // LVGL scroll_area_into_view, no animation/snap. Re-read the focus after
    // callbacks; deleting any ancestor removes the focused descendant as well.

    if (!focused_ || !focused_->update_layout())
        return false;

    Object *parent = focused_->parent();

    while (parent && focused_) {
        const Area     target = focused_->area();
        const Area     bounds = parent->area();
        const int32_t  left = bounds.x1 + parent->content_space(BorderSide::Left) - target.x1;
        const int32_t  right = target.x2 - (bounds.x2 - parent->content_space(BorderSide::Right));
        const int32_t  top = bounds.y1 + parent->content_space(BorderSide::Top) - target.y1;
        const int32_t  bottom = target.y2 - (bounds.y2 - parent->content_space(BorderSide::Bottom));
        int32_t        dx = left >= 0 && right >= 0 ? 0 : left > 0 ? left
                                                      : right > 0  ? -right
                                                                   : 0;
        int32_t        dy = top >= 0 && bottom >= 0 ? 0 : top > 0  ? top
                                                      : bottom > 0 ? -bottom
                                                                   : 0;
        const unsigned directions = unsigned(parent->scroll_direction());

        if (!(directions & unsigned(ScrollDirection::Horizontal)))
            dx = 0;

        if (!(directions & unsigned(ScrollDirection::Vertical)))
            dy = 0;

        if ((dx || dy) && !parent->scroll_by(clamp(dx, coord_min, coord_max), clamp(dy, coord_min, coord_max)))
            return false;

        if (!focused_)
            return false;

        // Parent can only be destroyed while also destroying the focused child.
        parent = parent->parent();
    }

    return focused_ != nullptr;
}

} // namespace lacon
