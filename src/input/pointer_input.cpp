/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/indev/lv_indev.c (search, press/release, reset query, wait release),
 * src/core/lv_obj_tree.c (reset input references on object deletion).
 * src/indev/lv_indev_scroll.c (threshold, axis selection, ancestor capture).
 * Event-driven pointer only, without hover, inertia, elastic scroll or timers. */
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

#include "pointer_input.hpp"
#include "core/object.hpp"
#include "core/group.hpp"
#include "display/display.hpp"

namespace lacon {

PointerInput *PointerInput::head_ = nullptr;

static bool enabled(const Object &object) noexcept {
    return (object.state() & State::Disabled) == State::Default;
}

static void clear_pressed(Object &object) noexcept {
    object.set_state(State(uint16_t(object.state()) & ~uint16_t(State::Pressed)));
}

PointerInput::PointerInput(Display &display) noexcept {
    if (!display.valid())
        return;

    for (PointerInput *input = head_; input; input = input->next_) {
        if (input->display_ == &display)
            return;
    }

    display_ = &display;
    next_ = head_;
    head_ = this;
}

PointerInput::~PointerInput() noexcept {
    // No user callbacks from destructors. The active object is alive or was reset.

    if (active_)
        clear_pressed(*active_);
    if (scroll_object_)
        scroll_object_->set_state(State(uint16_t(scroll_object_->state()) & ~uint16_t(State::Scrolled)));

    PointerInput **link = &head_;

    while (*link && *link != this)
        link = &(*link)->next_;

    if (*link)
        *link = next_;
}

void PointerInput::cancel_group(Group &group) noexcept {
    for (PointerInput *input = head_; input; input = input->next_) {
        if (input->active_ && input->active_->group() == &group)
            input->cancel();
    }
}

void PointerInput::object_deleted(Object *object) noexcept {
    for (PointerInput *input = head_; input; input = input->next_) {
        if (input->active_ != object && input->scroll_object_ != object)
            continue;
        // No callbacks from destruction; remove surviving pressed/scrolled states.

        if (input->active_ && input->active_ != object)
            clear_pressed(*input->active_);
        if (input->scroll_object_ && input->scroll_object_ != object)
            input->scroll_object_->set_state(State(uint16_t(input->scroll_object_->state()) & ~uint16_t(State::Scrolled)));
        input->active_ = nullptr;
        input->scroll_object_ = nullptr;
        input->click_eligible_ = false;
        input->reset_query_ = true;
        input->wait_release_ = input->down_;
    }
}

Object *PointerInput::search(Object &object, Point point) noexcept {
    if (object.hidden() || !object.draw_bounds().contains(point))
        return nullptr;

    // Reverse child order matches LVGL's topmost-first search. Nonclickable
    // children (Label) allow the parent Button to receive the press.

    for (Object *child = object.area().contains(point) ? object.last_child() : nullptr; child; child = child->previous_sibling()) {
        Object *found = search(*child, point);

        if (found)
            return found;
    }

    // Disabled clickable objects still occlude lower siblings, as in LVGL.

    return object.clickable() ? &object : nullptr;
}

Object *PointerInput::hit() const noexcept {
    if (!display_->root_ || !display_->bounds().contains(point_))
        return nullptr;

    if (!display_->root_->update_layout())
        return nullptr;

    return search(*display_->root_, point_);
}

bool PointerInput::retained() const noexcept {
    if (!active_ || !active_->press_locked() || !active_->clickable() || !enabled(*active_))
        return false;

    for (const Object *node = active_; node; node = node->parent()) {
        if (node->hidden())
            return false;
    }
    return true;
}

bool PointerInput::send(EventCode code) noexcept {
    if (!active_)
        return false;

    Object    *object = active_;
    const bool losing = code == EventCode::PressLost;

    // Like LVGL reset_core: clear before loss callbacks to prevent a nested
    // cancel() from sending PressLost to the same object a second time.

    if (losing)
        active_ = nullptr;

    const bool alive = object->send_event(code, this);

    if (!alive) {
        active_ = nullptr;
        click_eligible_ = false;
        reset_query_ = true;
        wait_release_ = down_;
        return false;
    }

    if (reset_query_)
        return false;

    if (losing)
        active_ = object; // Event confirms its lifetime; press() will search again.
    return active_ != nullptr;
}

void PointerInput::press(bool was_down) noexcept {
    if (!retained() && hit() != active_) {
        if (active_ && !send(EventCode::PressLost))
            return;

        // The previous callback may delete/reorder the newly hit object.
        // Search again instead of retaining an unprotected candidate pointer.

        active_ = hit();
        press_origin_ = point_;
        click_eligible_ = !was_down && active_ && enabled(*active_);
        if (click_eligible_ && active_->group() && active_->click_focusable()) {
            active_->group()->focus(*active_, false);
            if (reset_query_ || !active_)
                return;
        }
        if (click_eligible_ && !send(EventCode::Pressed))
            return;
    }

    if (!active_)
        return;

    if (!enabled(*active_)) {
        if (active_->press_locked()) {
            cancel();
            return;
        }
        clear_pressed(*active_);
        click_eligible_ = false;
        return;
    }

    if (!retained() && hit() != active_) {
        cancel();
        return;
    }

    send(EventCode::Pressing);
}

void PointerInput::release() noexcept {
    if (scroll_object_) {
        if (active_ && enabled(*active_) && !send(EventCode::Released))
            return;
        if (active_)
            clear_pressed(*active_);
        active_ = nullptr;
        click_eligible_ = false;
        finish_scroll();
        return;
    }
    if (!active_)
        return;

    if (!enabled(*active_)) {
        if (active_->press_locked()) {
            cancel();
            return;
        }
        clear_pressed(*active_);
        active_ = nullptr;
        click_eligible_ = false;
        return;
    }

    if (!retained() && hit() != active_) {
        cancel();
        return;
    }

    if (!send(EventCode::Released))
        return;
    if (click_eligible_ && enabled(*active_) && hit() == active_) {
        if (!send(EventCode::Clicked))
            return;
    }

    active_ = nullptr;
    click_eligible_ = false;
}

bool PointerInput::update(Point point, bool pressed) noexcept {
    if (!valid() || processing_ || point.x < coord_min || point.x > coord_max ||
        point.y < coord_min || point.y > coord_max)
        return false;

    if (display_->root_ && !display_->root_->update_layout())
        return false;

    const bool  was_down = down_;
    const Point delta { point.x - point_.x, point.y - point_.y };

    point_ = point;
    down_ = pressed;
    reset_query_ = false;
    processing_ = true;

    if (wait_release_) {
        if (!down_)
            wait_release_ = false;
    } else if (down_) {
        if (!was_down || !drag(delta))
            press(was_down);
    } else {
        release();
    }

    processing_ = false;
    return true;
}

void PointerInput::cancel() noexcept {
    Object *object = active_;

    active_ = nullptr;
    click_eligible_ = false;
    wait_release_ = down_;
    reset_query_ = true;

    // Guard recursive update also when cancel() is called outside update().

    const bool was_processing = processing_;

    processing_ = true;
    if (object)
        object->send_event(EventCode::PressLost, this);

    // Keep the registered scroll pointer until after PressLost: that callback
    // can delete its ancestor; object_deleted then clears it before we use it.

    finish_scroll();
    processing_ = was_processing;
}

namespace {

bool visible(const Object &object) noexcept {
    for (const Object *node = &object; node; node = node->parent()) {
        if (node->hidden())
            return false;
    }

    return true;
}

} // namespace

Object *PointerInput::find_scroll(Object *start, int32_t dx, int32_t dy) const noexcept {
    const int64_t ax = dx < 0 ? -int64_t(dx) : dx;
    const int64_t ay = dy < 0 ? -int64_t(dy) : dy;
    const bool    horizontal = ax > ay;
    const int32_t delta = horizontal ? dx : dy;

    if (!delta)
        return nullptr;
    Object *child = nullptr;

    for (Object *object = start; object; child = object, object = object->parent()) {
        const unsigned axis = horizontal ? unsigned(ScrollDirection::Horizontal) : unsigned(ScrollDirection::Vertical);

        if (child && !(unsigned(child->scroll_chain_direction()) & axis))
            break;
        if (!visible(*object) || !enabled(*object))
            continue;

        if (!(unsigned(object->scroll_direction()) & axis))
            continue;

        const Size    extent = object->scroll_extent();
        const int32_t offset = horizontal ? object->scroll_x() : object->scroll_y();
        const int32_t limit = horizontal ? extent.width : extent.height;

        // LVGL real-match branch, without elastic fallback candidates.

        if ((delta > 0 && offset > 0) || (delta < 0 && offset < limit))
            return object;
    }

    return nullptr;
}

bool PointerInput::drag(Point delta) noexcept {
    if (!scroll_object_) {
        if (!active_ || !enabled(*active_) || !visible(*active_))
            return false;

        const int32_t dx = point_.x - press_origin_.x;
        const int32_t dy = point_.y - press_origin_.y;
        const int64_t ax = dx < 0 ? -int64_t(dx) : dx;
        const int64_t ay = dy < 0 ? -int64_t(dy) : dy;

        if (ax < drag_limit && ay < drag_limit)
            return false;
        scroll_object_ = find_scroll(active_, dx, dy);
        if (!scroll_object_)
            return false;
        scroll_horizontal_ = ax > ay;
        click_eligible_ = false;
        clear_pressed(*active_);
        if (!scroll_object_->send_event(EventCode::ScrollBegin) || reset_query_)
            return true;
    }
    if (!scroll_object_ || reset_query_)
        return true;

    const unsigned axis = scroll_horizontal_ ? unsigned(ScrollDirection::Horizontal) : unsigned(ScrollDirection::Vertical);

    if (!visible(*scroll_object_) || !enabled(*scroll_object_) ||
        !(unsigned(scroll_object_->scroll_direction()) & axis) ||
        (active_ && (!visible(*active_) || !enabled(*active_)))) {
        cancel();
        return true;
    }
    if (active_ && !send(EventCode::Pressing))
        return true;

    if (!scroll_object_ || reset_query_)
        return true;

    if (!visible(*scroll_object_) || !enabled(*scroll_object_) ||
        !(unsigned(scroll_object_->scroll_direction()) & axis) ||
        (active_ && (!visible(*active_) || !enabled(*active_)))) {
        cancel();
        return true;
    }
    if (!scroll_object_->scroll_step(scroll_horizontal_ ? delta.x : 0, scroll_horizontal_ ? 0 : delta.y) && !reset_query_)
        cancel();
    return true;
}

void PointerInput::finish_scroll() noexcept {
    Object *object = scroll_object_;

    scroll_object_ = nullptr;
    if (object)
        object->send_event(EventCode::ScrollEnd);
}

bool PointerInput::wheel(Point point, int32_t dx, int32_t dy) noexcept {
    if (!valid() || processing_ || point.x < coord_min || point.x > coord_max ||
        point.y < coord_min || point.y > coord_max)
        return false;

    if (down_ || wait_release_)
        return true;

    if (display_->root_ && !display_->root_->update_layout())
        return false;
    point_ = point;

    Object *object = find_scroll(hit(), dx, dy);
    if (!object)
        return true;

    const int64_t ax = dx < 0 ? -int64_t(dx) : dx;
    const int64_t ay = dy < 0 ? -int64_t(dy) : dy;

    processing_ = true;

    const bool result = object->scroll_by(ax > ay ? dx : 0, ax > ay ? 0 : dy);

    processing_ = false;
    return result;
}

} // namespace lacon
