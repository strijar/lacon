/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/indev/lv_indev.c (search, press/release, reset query, wait release),
 * src/core/lv_obj_tree.c (reset input references on object deletion).
 * Event-driven pointer only, without hover, scrolling, focus groups or timers. */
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

    PointerInput **link = &head_;

    while (*link && *link != this)
        link = &(*link)->next_;

    if (*link)
        *link = next_;
}

void PointerInput::object_deleted(Object *object) noexcept {
    for (PointerInput *input = head_; input; input = input->next_) {
        if (input->active_ != object)
            continue;

        input->active_ = nullptr;
        input->click_eligible_ = false;
        input->reset_query_ = true;
        input->wait_release_ = input->down_;
    }
}

Object *PointerInput::search(Object &object, Point point) noexcept {
    if (object.hidden() || !object.area().contains(point))
        return nullptr;

    // Reverse child order matches LVGL's topmost-first search. Nonclickable
    // children (Label) allow the parent Button to receive the press.

    for (Object *child = object.last_child(); child; child = child->previous_sibling()) {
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
    if (hit() != active_) {
        if (active_ && !send(EventCode::PressLost))
            return;

        // The previous callback may delete/reorder the newly hit object.
        // Search again instead of retaining an unprotected candidate pointer.

        active_ = hit();
        click_eligible_ = !was_down && active_ && enabled(*active_);
        if (click_eligible_ && !send(EventCode::Pressed))
            return;
    }

    if (!active_)
        return;

    if (!enabled(*active_)) {
        clear_pressed(*active_);
        click_eligible_ = false;
        return;
    }

    if (hit() != active_) {
        cancel();
        return;
    }

    send(EventCode::Pressing);
}

void PointerInput::release() noexcept {
    if (!active_)
        return;

    if (!enabled(*active_)) {
        clear_pressed(*active_);
        active_ = nullptr;
        click_eligible_ = false;
        return;
    }

    if (hit() != active_) {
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

    const bool was_down = down_;

    point_ = point;
    down_ = pressed;
    reset_query_ = false;
    processing_ = true;

    if (wait_release_) {
        if (!down_)
            wait_release_ = false;
    } else if (down_) {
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
    processing_ = was_processing;
}

} // namespace lacon
