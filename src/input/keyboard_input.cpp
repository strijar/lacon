/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/indev/lv_indev.c (indev_keypad_proc). */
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

#include "keyboard_input.hpp"
#include "pointer_input.hpp"
#include "core/object.hpp"
#include "core/text_private.hpp"

namespace lacon {

KeyboardInput::KeyboardInput(Group &group) noexcept
    : group_(group) {
    if (!group_.keyboard_) {
        group_.keyboard_ = this;
        valid_ = true;
    }
}

KeyboardInput::~KeyboardInput() noexcept {
    if (!valid_)
        return;

    if (pressed_)
        pressed_->set_state(State(uint16_t(pressed_->state()) & ~uint16_t(State::Pressed)));

    group_.keyboard_ = nullptr;
}

void KeyboardInput::removed(Object &object) noexcept {
    if (pressed_ == &object) {
        pressed_ = nullptr;
        cancelled_ = true;
    }
}

void KeyboardInput::cancel() noexcept {
    Object *object = pressed_;

    pressed_ = nullptr;
    held_ = 0;
    cancelled_ = true;

    const bool was_processing = processing_;

    processing_ = true;

    if (object)
        object->send_event(EventCode::PressLost);
    processing_ = was_processing;
}

bool KeyboardInput::send(EventCode code) noexcept {
    if (!pressed_)
        return false;

    if (pressed_ != group_.focused_ || !Group::eligible(pressed_)) {
        cancel();
        return false;
    }

    const bool alive = pressed_->send_event(code); // null param distinguishes keyboard from pointer.

    return alive && pressed_ && !cancelled_;
}

bool KeyboardInput::submit(uint32_t key, bool down) noexcept {
    if (!valid_ || processing_ || !key)
        return false;

    processing_ = true;
    cancelled_ = false;

    if (down) {
        PointerInput::cancel_group(group_);

        if (held_ && held_ != key)
            cancel();

        const bool repeat = held_ == key;

        held_ = key;

        if (key == uint32_t(Key::Next))
            group_.focus_next();
        else if (key == uint32_t(Key::Previous))
            group_.focus_previous();
        else if (key == uint32_t(Key::Enter)) {
            if (!repeat) {
                if (group_.ensure_focus()) {
                    // ensure_focus may cancel the prior press while changing focus.
                    cancelled_ = false;
                    held_ = key;
                    pressed_ = group_.focused_;

                    if (group_.send_key(key) && pressed_ && !cancelled_)
                        send(EventCode::Pressed);
                }

            } else
                send(EventCode::Pressing);
        } else {
            if (group_.ensure_focus()) {
                Object *target = group_.focused_;

                if (group_.send_key(key) && key == uint32_t(Key::Escape) && group_.focused_ == target)
                    target->send_event(EventCode::Cancel);
            }

        }

    } else if (held_ == key) {
        held_ = 0;

        if (key == uint32_t(Key::Enter)) {
            if (send(EventCode::Released))
                send(EventCode::Clicked);
            pressed_ = nullptr;
        }

    }
    processing_ = false;
    return true;
}

bool KeyboardInput::submit_text(const char *text) noexcept {
    if (!valid_ || processing_ || !text)
        return false;

    std::size_t byte = 0;
    uint32_t    scalar;

    while (text[byte]) {
        if (!text_next_valid(text, byte, scalar) || scalar < 32 || (scalar >= 127 && scalar < 160))
            return false;
    }

    if (!byte)
        return true;

    processing_ = true;
    PointerInput::cancel_group(group_);

    bool    result = group_.ensure_focus();
    Object *target = group_.focused_;

    byte = 0;

    while (result && text[byte]) {
        if (group_.focused_ != target || !Group::eligible(target)) {
            result = false;
            break;
        }
        scalar = text_next(text, byte);
        result = target->send_event(EventCode::Key, &scalar);
    }

    processing_ = false;
    return result;
}

} // namespace lacon
