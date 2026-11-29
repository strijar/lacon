/* Adapted from LVGL 9.5 e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/widgets/keyboard/lv_keyboard.c/.h (modes/maps and Textarea actions),
 * src/widgets/buttonmatrix/lv_buttonmatrix.c (weighted rows, hit testing,
 * navigation and Items states). Compact native C++ maps, no per-key Objects.
 * Labels are independent from actions; owned custom maps are per Keyboard.
 * No popovers, repeat timers, checkable matrix modes, RTL or encoder. */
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

#include "keyboard.hpp"
#include "textarea.hpp"
#include "core/math.hpp"
#include "core/text_private.hpp"
#include "draw/draw.hpp"
#include "input/pointer_input.hpp"
#include <cstring>
#include <new>

namespace lacon {

namespace {

bool valid_mode(KeyboardMode mode) noexcept {
    return uint8_t(mode) < 8;
}

uint8_t mixed_opacity(int32_t value, uint8_t parent) noexcept {
    const uint8_t own = uint8_t(clamp(value, 0, 255));

    return parent >= 253 ? own : uint8_t((uint32_t(own) * parent) >> 8);
}

} // namespace

KeyboardMap::~KeyboardMap() noexcept {
    clear();
}

void KeyboardMap::clear() noexcept {
    for (uint32_t i = 0; i < count_; ++i)
        delete[] entries_[i].text;

    delete[] entries_;
    entries_ = nullptr;
    count_ = capacity_ = 0;
    row_ = 0;
}

bool KeyboardMap::add_key(const char *text, uint8_t width, KeyboardAction action, KeyboardMode mode, KeyboardControl control) noexcept {
    if (!text || !width || width > 15 || count_ == 1024 || uint8_t(action) > uint8_t(KeyboardAction::ToggleSign) ||
        !valid_mode(mode) || (uint8_t(control) & ~7U))
        return false;

    std::size_t length = 0;
    uint32_t    scalar;

    while (text[length]) {
        if (!text_next_valid(text, length, scalar) || scalar < 32 || (scalar >= 127 && scalar < 160))
            return false;
    }

    if (length >= std::size_t(PTRDIFF_MAX))
        return false;

    char *copy = new (std::nothrow) char[length + 1];

    if (!copy)
        return false;

    std::memcpy(copy, text, length + 1);

    if (count_ == capacity_) {
        const uint32_t capacity = capacity_ ? capacity_ * 2 : 16;
        Entry         *replacement = new (std::nothrow) Entry[capacity];

        if (!replacement) {
            delete[] copy;
            return false;
        }

        for (uint32_t i = 0; i < count_; ++i)
            replacement[i] = entries_[i];

        delete[] entries_;
        entries_ = replacement;
        capacity_ = capacity;
    }

    entries_[count_++] = { copy, row_, width, action, mode, control };
    return true;
}

bool KeyboardMap::new_row() noexcept {
    if (!count_ || entries_[count_ - 1].row != row_ || row_ == 31)
        return false;

    ++row_;
    return true;
}

bool KeyboardMap::copy_from(const KeyboardMap &other) noexcept {
    for (uint32_t i = 0; i < other.count_; ++i) {
        const Entry &entry = other.entries_[i];

        row_ = entry.row;
        if (!add_key(entry.text, entry.width, entry.action, entry.mode, entry.control))
            return false;
    }

    return true;
}

struct Keyboard::Activation {
    bool accepted = false;
};

Keyboard::Keyboard(Object *parent) noexcept
    : Object(parent) {
}

Keyboard::~Keyboard() noexcept {
    detach_textarea();

    for (KeyboardMap *map : maps_)
        delete map;
}

void Keyboard::detach_textarea() noexcept {
    if (!textarea_)
        return;

    if (target_previous_)
        target_previous_->target_next_ = target_next_;
    else
        textarea_->keyboards_ = target_next_;

    if (target_next_)
        target_next_->target_previous_ = target_previous_;

    textarea_ = nullptr;
    target_previous_ = target_next_ = nullptr;
}

void Keyboard::set_textarea(Textarea *textarea) noexcept {
    if (textarea_ == textarea)
        return;

    detach_textarea();
    textarea_ = textarea;

    if (textarea_) {
        target_next_ = textarea_->keyboards_;
        if (target_next_)
            target_next_->target_previous_ = this;
        textarea_->keyboards_ = this;
    }
}

bool Keyboard::set_font(const Font &font) noexcept {
    return font.valid() && set_local_style(StyleProperty::TextFont, &font);
}

bool Keyboard::has_map(KeyboardMode mode) const noexcept {
    return valid_mode(mode) && (uint8_t(mode) < 4 || maps_[uint8_t(mode)]);
}

bool Keyboard::set_mode(KeyboardMode mode) noexcept {
    if (!has_map(mode))
        return false;

    if (mode_ == mode)
        return true;

    mode_ = mode;
    selected_ = pressed_ = keyboard_button_none;
    press_cancelled_ = true;
    invalidate();

    return true;
}

bool Keyboard::set_map(KeyboardMode mode, const KeyboardMap &map) noexcept {
    if (!valid_mode(mode) || !map.count_)
        return false;

    auto *copy = new (std::nothrow) KeyboardMap;

    if (!copy)
        return false;

    if (!copy->copy_from(map)) {
        delete copy;
        return false;
    }

    delete maps_[uint8_t(mode)];
    maps_[uint8_t(mode)] = copy;

    if (mode == mode_) {
        selected_ = pressed_ = keyboard_button_none;
        press_cancelled_ = true;
    }

    press_cancelled_ = true;
    invalidate();

    return true;
}

bool Keyboard::reset_map(KeyboardMode mode) noexcept {
    if (!valid_mode(mode))
        return false;

    delete maps_[uint8_t(mode)];
    maps_[uint8_t(mode)] = nullptr;

    if (mode == mode_) {
        mode_ = uint8_t(mode) >= 4 ? KeyboardMode::TextLower : mode;
        selected_ = pressed_ = keyboard_button_none;
        press_cancelled_ = true;
    }

    invalidate();
    return true;
}

const KeyboardMap::Entry *Keyboard::entries(uint32_t &count) const noexcept {
    using A = KeyboardAction;
    using M = KeyboardMode;
    using C = KeyboardControl;

    static const KeyboardMap::Entry lower[] = {
        {"1#",     0, 5, A::ChangeMode, M::Special,   C::Checked},
        { "q",     0, 4, A::Text,       M::TextLower, C::None   },
        { "w",     0, 4, A::Text,       M::TextLower, C::None   },
        { "e",     0, 4, A::Text,       M::TextLower, C::None   },
        { "r",     0, 4, A::Text,       M::TextLower, C::None   },
        { "t",     0, 4, A::Text,       M::TextLower, C::None   },
        { "y",     0, 4, A::Text,       M::TextLower, C::None   },
        { "u",     0, 4, A::Text,       M::TextLower, C::None   },
        { "i",     0, 4, A::Text,       M::TextLower, C::None   },
        { "o",     0, 4, A::Text,       M::TextLower, C::None   },
        { "p",     0, 4, A::Text,       M::TextLower, C::None   },
        { "Back",  0, 7, A::Backspace,  M::TextLower, C::Checked},
        { "ABC",   1, 6, A::ChangeMode, M::TextUpper, C::Checked},
        { "a",     1, 3, A::Text,       M::TextLower, C::None   },
        { "s",     1, 3, A::Text,       M::TextLower, C::None   },
        { "d",     1, 3, A::Text,       M::TextLower, C::None   },
        { "f",     1, 3, A::Text,       M::TextLower, C::None   },
        { "g",     1, 3, A::Text,       M::TextLower, C::None   },
        { "h",     1, 3, A::Text,       M::TextLower, C::None   },
        { "j",     1, 3, A::Text,       M::TextLower, C::None   },
        { "k",     1, 3, A::Text,       M::TextLower, C::None   },
        { "l",     1, 3, A::Text,       M::TextLower, C::None   },
        { "Enter", 1, 7, A::Enter,      M::TextLower, C::Checked},
        { "_",     2, 1, A::Text,       M::TextLower, C::None   },
        { "-",     2, 1, A::Text,       M::TextLower, C::None   },
        { "z",     2, 1, A::Text,       M::TextLower, C::None   },
        { "x",     2, 1, A::Text,       M::TextLower, C::None   },
        { "c",     2, 1, A::Text,       M::TextLower, C::None   },
        { "v",     2, 1, A::Text,       M::TextLower, C::None   },
        { "b",     2, 1, A::Text,       M::TextLower, C::None   },
        { "n",     2, 1, A::Text,       M::TextLower, C::None   },
        { "m",     2, 1, A::Text,       M::TextLower, C::None   },
        { ".",     2, 1, A::Text,       M::TextLower, C::None   },
        { ",",     2, 1, A::Text,       M::TextLower, C::None   },
        { ":",     2, 1, A::Text,       M::TextLower, C::None   },
        { "Close", 3, 2, A::Cancel,     M::TextLower, C::Checked},
        { "Lang",  3, 2, A::NextLayout, M::TextLower, C::Checked},
        { "Left",  3, 2, A::Left,       M::TextLower, C::Checked},
        { " ",     3, 6, A::Text,       M::TextLower, C::None   },
        { "Right", 3, 2, A::Right,      M::TextLower, C::Checked},
        { "OK",    3, 2, A::Ready,      M::TextLower, C::Checked},
    };

    static const KeyboardMap::Entry upper[] = {
        {"1#",     0, 5, A::ChangeMode, M::Special,   C::Checked},
        { "Q",     0, 4, A::Text,       M::TextLower, C::None   },
        { "W",     0, 4, A::Text,       M::TextLower, C::None   },
        { "E",     0, 4, A::Text,       M::TextLower, C::None   },
        { "R",     0, 4, A::Text,       M::TextLower, C::None   },
        { "T",     0, 4, A::Text,       M::TextLower, C::None   },
        { "Y",     0, 4, A::Text,       M::TextLower, C::None   },
        { "U",     0, 4, A::Text,       M::TextLower, C::None   },
        { "I",     0, 4, A::Text,       M::TextLower, C::None   },
        { "O",     0, 4, A::Text,       M::TextLower, C::None   },
        { "P",     0, 4, A::Text,       M::TextLower, C::None   },
        { "Back",  0, 7, A::Backspace,  M::TextLower, C::Checked},
        { "abc",   1, 6, A::ChangeMode, M::TextLower, C::Checked},
        { "A",     1, 3, A::Text,       M::TextLower, C::None   },
        { "S",     1, 3, A::Text,       M::TextLower, C::None   },
        { "D",     1, 3, A::Text,       M::TextLower, C::None   },
        { "F",     1, 3, A::Text,       M::TextLower, C::None   },
        { "G",     1, 3, A::Text,       M::TextLower, C::None   },
        { "H",     1, 3, A::Text,       M::TextLower, C::None   },
        { "J",     1, 3, A::Text,       M::TextLower, C::None   },
        { "K",     1, 3, A::Text,       M::TextLower, C::None   },
        { "L",     1, 3, A::Text,       M::TextLower, C::None   },
        { "Enter", 1, 7, A::Enter,      M::TextLower, C::Checked},
        { "_",     2, 1, A::Text,       M::TextLower, C::None   },
        { "-",     2, 1, A::Text,       M::TextLower, C::None   },
        { "Z",     2, 1, A::Text,       M::TextLower, C::None   },
        { "X",     2, 1, A::Text,       M::TextLower, C::None   },
        { "C",     2, 1, A::Text,       M::TextLower, C::None   },
        { "V",     2, 1, A::Text,       M::TextLower, C::None   },
        { "B",     2, 1, A::Text,       M::TextLower, C::None   },
        { "N",     2, 1, A::Text,       M::TextLower, C::None   },
        { "M",     2, 1, A::Text,       M::TextLower, C::None   },
        { ".",     2, 1, A::Text,       M::TextLower, C::None   },
        { ",",     2, 1, A::Text,       M::TextLower, C::None   },
        { ":",     2, 1, A::Text,       M::TextLower, C::None   },
        { "Close", 3, 2, A::Cancel,     M::TextLower, C::Checked},
        { "Lang",  3, 2, A::NextLayout, M::TextLower, C::Checked},
        { "Left",  3, 2, A::Left,       M::TextLower, C::Checked},
        { " ",     3, 6, A::Text,       M::TextLower, C::None   },
        { "Right", 3, 2, A::Right,      M::TextLower, C::Checked},
        { "OK",    3, 2, A::Ready,      M::TextLower, C::Checked},
    };

    static const KeyboardMap::Entry special[] = {
        {"1",      0, 1, A::Text,       M::TextLower, C::None   },
        { "2",     0, 1, A::Text,       M::TextLower, C::None   },
        { "3",     0, 1, A::Text,       M::TextLower, C::None   },
        { "4",     0, 1, A::Text,       M::TextLower, C::None   },
        { "5",     0, 1, A::Text,       M::TextLower, C::None   },
        { "6",     0, 1, A::Text,       M::TextLower, C::None   },
        { "7",     0, 1, A::Text,       M::TextLower, C::None   },
        { "8",     0, 1, A::Text,       M::TextLower, C::None   },
        { "9",     0, 1, A::Text,       M::TextLower, C::None   },
        { "0",     0, 1, A::Text,       M::TextLower, C::None   },
        { "Back",  0, 2, A::Backspace,  M::TextLower, C::Checked},
        { "abc",   1, 2, A::ChangeMode, M::TextLower, C::Checked},
        { "+",     1, 1, A::Text,       M::TextLower, C::None   },
        { "&",     1, 1, A::Text,       M::TextLower, C::None   },
        { "/",     1, 1, A::Text,       M::TextLower, C::None   },
        { "*",     1, 1, A::Text,       M::TextLower, C::None   },
        { "=",     1, 1, A::Text,       M::TextLower, C::None   },
        { "%",     1, 1, A::Text,       M::TextLower, C::None   },
        { "!",     1, 1, A::Text,       M::TextLower, C::None   },
        { "?",     1, 1, A::Text,       M::TextLower, C::None   },
        { "#",     1, 1, A::Text,       M::TextLower, C::None   },
        { "<",     1, 1, A::Text,       M::TextLower, C::None   },
        { ">",     1, 1, A::Text,       M::TextLower, C::None   },
        { "\\",    2, 1, A::Text,       M::TextLower, C::None   },
        { "@",     2, 1, A::Text,       M::TextLower, C::None   },
        { "$",     2, 1, A::Text,       M::TextLower, C::None   },
        { "(",     2, 1, A::Text,       M::TextLower, C::None   },
        { ")",     2, 1, A::Text,       M::TextLower, C::None   },
        { "{",     2, 1, A::Text,       M::TextLower, C::None   },
        { "}",     2, 1, A::Text,       M::TextLower, C::None   },
        { "[",     2, 1, A::Text,       M::TextLower, C::None   },
        { "]",     2, 1, A::Text,       M::TextLower, C::None   },
        { ";",     2, 1, A::Text,       M::TextLower, C::None   },
        { "\"",    2, 1, A::Text,       M::TextLower, C::None   },
        { "'",     2, 1, A::Text,       M::TextLower, C::None   },
        { "Close", 3, 2, A::Cancel,     M::TextLower, C::Checked},
        { "Lang",  3, 2, A::NextLayout, M::TextLower, C::Checked},
        { "Left",  3, 2, A::Left,       M::TextLower, C::Checked},
        { " ",     3, 6, A::Text,       M::TextLower, C::None   },
        { "Right", 3, 2, A::Right,      M::TextLower, C::Checked},
        { "OK",    3, 2, A::Ready,      M::TextLower, C::Checked},
    };

    static const KeyboardMap::Entry number[] = {
        {"1",      0, 1, A::Text,       M::TextLower, C::None   },
        { "2",     0, 1, A::Text,       M::TextLower, C::None   },
        { "3",     0, 1, A::Text,       M::TextLower, C::None   },
        { "Close", 0, 2, A::Cancel,     M::TextLower, C::Checked},
        { "4",     1, 1, A::Text,       M::TextLower, C::None   },
        { "5",     1, 1, A::Text,       M::TextLower, C::None   },
        { "6",     1, 1, A::Text,       M::TextLower, C::None   },
        { "OK",    1, 2, A::Ready,      M::TextLower, C::Checked},
        { "7",     2, 1, A::Text,       M::TextLower, C::None   },
        { "8",     2, 1, A::Text,       M::TextLower, C::None   },
        { "9",     2, 1, A::Text,       M::TextLower, C::None   },
        { "Back",  2, 2, A::Backspace,  M::TextLower, C::Checked},
        { "+/-",   3, 1, A::ToggleSign, M::TextLower, C::Checked},
        { "0",     3, 1, A::Text,       M::TextLower, C::None   },
        { ".",     3, 1, A::Text,       M::TextLower, C::None   },
        { "Left",  3, 1, A::Left,       M::TextLower, C::Checked},
        { "Right", 3, 1, A::Right,      M::TextLower, C::Checked},
    };

    if (const KeyboardMap *map = maps_[uint8_t(mode_)]) {
        count = map->count_;
        return map->entries_;
    }

    switch (mode_) {
        case M::TextLower:
            count = sizeof(lower) / sizeof(*lower);
            return lower;

        case M::TextUpper:
            count = sizeof(upper) / sizeof(*upper);
            return upper;

        case M::Special:
            count = sizeof(special) / sizeof(*special);
            return special;

        case M::Number:
            count = sizeof(number) / sizeof(*number);
            return number;

        default:
            count = 0;
            return nullptr;
    }
}

uint32_t Keyboard::button_count() const noexcept {
    uint32_t count;

    entries(count);
    return count;
}

const char *Keyboard::button_text(uint32_t button) const noexcept {
    uint32_t    count;
    const auto *map = entries(count);

    return button < count ? map[button].text : "";
}

bool Keyboard::enabled(uint32_t button) const noexcept {
    uint32_t    count;
    const auto *map = entries(count);

    return button < count && !(uint8_t(map[button].control) & uint8_t(KeyboardControl::Hidden | KeyboardControl::Disabled));
}

Area Keyboard::button_area(uint32_t button) const noexcept {
    uint32_t    count;
    const auto *map = entries(count);

    if (button >= count)
        return {};

    const int32_t left = content_space(BorderSide::Left), top = content_space(BorderSide::Top);
    const int32_t right = content_space(BorderSide::Right), bottom = content_space(BorderSide::Bottom);
    const int32_t row_gap = style_value(StyleProperty::PadRow).number;
    const int32_t column_gap = style_value(StyleProperty::PadColumn).number;

    if (left < 0 || top < 0 || right < 0 || bottom < 0 || row_gap < 0 || column_gap < 0 || row_gap > coord_max || column_gap > coord_max)
        return {};

    uint32_t first = button, end = button + 1, units = 0, before = 0;

    while (first && map[first - 1].row == map[button].row)
        --first;

    while (end < count && map[end].row == map[button].row)
        ++end;

    for (uint32_t i = first; i < end; ++i) {
        units += map[i].width;
        if (i < button)
            before += map[i].width;
    }

    const uint32_t rows = map[count - 1].row + 1, row = map[button].row;
    const int64_t  w = int64_t(width()) - left - right - int64_t(column_gap) * (end - first - 1);
    const int64_t  h = int64_t(height()) - top - bottom - int64_t(row_gap) * (rows - 1);

    if (w <= 0 || h <= 0)
        return {};

    const int64_t x = int64_t(area().x1) + left + int64_t(button - first) * column_gap;
    const int64_t y = int64_t(area().y1) + top + int64_t(row) * row_gap;
    const Area    bounds = { int32_t(x + w * before / units), int32_t(y + h * row / rows), int32_t(x + w * (before + map[button].width) / units - 1), int32_t(y + h * (row + 1) / rows - 1) };

    return bounds;
}

bool Keyboard::set_selected_button(uint32_t button) noexcept {
    if (button != keyboard_button_none && !enabled(button))
        return false;

    selected_ = button;
    invalidate();
    return true;
}

uint32_t Keyboard::hit(Point point) const noexcept {
    const uint32_t count = button_count();

    for (uint32_t i = 0; i < count; ++i)
        if (enabled(i) && button_area(i).contains(point))
            return i;

    return keyboard_button_none;
}

bool Keyboard::activate_button(uint32_t button) noexcept {
    if (!enabled(button) || (state() & State::Disabled) != State::Default)
        return false;

    selected_ = button;
    invalidate();

    Activation activation;

    if (!send_event(EventCode::ValueChanged, &activation))
        return false;

    return activation.accepted;
}

void Keyboard::perform(Event &event, Activation &activation) noexcept {
    uint32_t    count;
    const auto *map = entries(count);

    if (selected_ >= count || !enabled(selected_) || (state() & State::Disabled) != State::Default)
        return;

    // Copy metadata before any dispatch: callbacks may replace the map.

    const KeyboardMap::Entry entry = map[selected_];

    if (entry.action == KeyboardAction::ChangeMode) {
        activation.accepted = set_mode(entry.mode);
        return;
    }

    if (entry.action == KeyboardAction::NextLayout) {
        unsigned start = uint8_t(mode_) >= 4 ? uint8_t(mode_) - 3 : 0;

        for (unsigned step = 1; step <= 5; ++step) {
            const unsigned next = (start + step) % 5;
            const auto     mode = next ? KeyboardMode(next + 3) : KeyboardMode::TextLower;

            if (has_map(mode)) {
                activation.accepted = set_mode(mode);
                return;
            }
        }
    }

    if (entry.action == KeyboardAction::Ready || entry.action == KeyboardAction::Cancel) {
        const EventCode code = entry.action == KeyboardAction::Ready ? EventCode::Ready : EventCode::Cancel;

        if (!send_event(code) || event.stopped())
            return;

        activation.accepted = !textarea_ || textarea_->send_event(code);
        return;
    }

    Textarea *target = textarea_;

    if (!target || (target->state() & State::Disabled) != State::Default)
        return;

    switch (entry.action) {
        case KeyboardAction::Text:
            activation.accepted = target->add_text(entry.text);
            return;

        case KeyboardAction::Backspace:
            activation.accepted = target->delete_char();
            return;

        case KeyboardAction::Delete:
            activation.accepted = target->delete_char_forward();
            return;

        case KeyboardAction::Left:
            target->set_cursor_position(target->cursor_position() ? target->cursor_position() - 1 : 0);
            activation.accepted = true;
            return;

        case KeyboardAction::Right:
            target->set_cursor_position(target->cursor_position() + (target->cursor_position() < target->length()));
            activation.accepted = true;
            return;

        case KeyboardAction::Enter:
            activation.accepted = target->one_line() ? target->send_event(EventCode::Ready) : target->add_text("\n");
            return;

        case KeyboardAction::ToggleSign: {
            const char       *text = target->text();
            const std::size_t length = std::strlen(text);
            const bool        sign = text[0] == '+' || text[0] == '-';
            const uint32_t    cursor = target->cursor_position();

            if (length > std::size_t(PTRDIFF_MAX) - 2)
                return;

            char *replacement = new (std::nothrow) char[length + 2];

            if (!replacement)
                return;

            if (sign) {
                std::memcpy(replacement, text, length + 1);
                replacement[0] = text[0] == '-' ? '+' : '-';
            } else {
                replacement[0] = '-';
                std::memcpy(replacement + 1, text, length + 1);
            }

            const bool ok = target->set_text(replacement);

            delete[] replacement;

            if (!ok || event.stopped())
                return;

            if (textarea_ == target)
                target->set_cursor_position(cursor + (sign ? 0 : 1));

            activation.accepted = true;
            return;
        }

        default:
            return;
    }
}

void Keyboard::navigate(uint32_t key) noexcept {
    const uint32_t count = button_count();

    if (!count)
        return;

    if (selected_ >= count) {
        for (uint32_t i = 0; i < count; ++i)
            if (enabled(i)) {
                set_selected_button(i);
                return;
            }
        return;
    }

    if (key == uint32_t(Key::Left) || key == uint32_t(Key::Right)) {
        const bool forward = key == uint32_t(Key::Right);
        uint32_t   next = selected_;

        for (uint32_t i = 0; i < count; ++i) {
            next = forward ? (next + 1) % count : (next ? next - 1 : count - 1);
            if (enabled(next)) {
                set_selected_button(next);
                return;
            }
        }
    } else {
        const Area    current = button_area(selected_);
        const int32_t center = current.x1 + current.width() / 2;
        const int32_t gap = style_value(StyleProperty::PadColumn).number;
        const bool    down = key == uint32_t(Key::Down);

        for (int32_t i = int32_t(selected_) + (down ? 1 : -1); i >= 0 && i < int32_t(count); i += down ? 1 : -1) {
            const Area next = button_area(uint32_t(i));

            if (!enabled(uint32_t(i)) || next.empty())
                continue;

            if ((down ? next.y1 > current.y1 : next.y1 < current.y1) &&
                center >= next.x1 - (down ? 0 : gap) && center <= next.x2 + (down ? gap : 0)) {
                set_selected_button(uint32_t(i));
                return;
            }
        }
    }
}

void Keyboard::on_event(Event &event) noexcept {
    const bool was_pressed = (state() & State::Pressed) != State::Default;

    Object::on_event(event);

    if (event.stopped())
        return;

    if (event.code() == EventCode::ValueChanged && event.param()) {
        perform(event, *static_cast<Activation *>(event.param()));
        return;
    }

    if ((state() & State::Disabled) != State::Default)
        return;

    if (event.code() == EventCode::Pressed || event.code() == EventCode::Pressing) {
        if (event.code() == EventCode::Pressed)
            press_cancelled_ = false;
        if (press_cancelled_)
            return;

        const auto *input = static_cast<const PointerInput *>(event.param());

        if (input) {
            pressed_ = input->scrolling() ? keyboard_button_none : hit(input->point());
            selected_ = pressed_;
        } else {
            pressed_ = selected_;
        }
        invalidate();
    } else if (event.code() == EventCode::PressLost || event.code() == EventCode::ScrollBegin) {
        pressed_ = keyboard_button_none;
        press_cancelled_ = true;
        invalidate();
    } else if (event.code() == EventCode::Released) {
        const auto    *input = static_cast<const PointerInput *>(event.param());
        const uint32_t button = pressed_;

        pressed_ = keyboard_button_none;

        if (was_pressed && (!input || !input->scrolling()) && enabled(button))
            activate_button(button);
        return;
    } else if (event.code() == EventCode::Focused && (state() & State::FocusKey) != State::Default) {
        if (selected_ == keyboard_button_none)
            navigate(uint32_t(Key::Right));
    } else if (event.code() == EventCode::Key) {
        const uint32_t key = event.key();

        if (key == uint32_t(Key::Left) || key == uint32_t(Key::Right) || key == uint32_t(Key::Up) || key == uint32_t(Key::Down))
            navigate(key);
    }
}

bool Keyboard::on_draw(Layer &layer) const noexcept {
    if (!Object::on_draw(layer))
        return false;

    uint32_t    count;
    const auto *map = entries(count);
    const Area  saved = layer.clip();
    Area        panel;

    if (!area().intersect(saved, panel))
        return true;

    for (uint32_t i = 0; i < count; ++i) {
        if (uint8_t(map[i].control) & uint8_t(KeyboardControl::Hidden))
            continue;

        const Area bounds = button_area(i);
        Area       clip;

        if (bounds.empty() || !panel.intersect(bounds, clip))
            continue;

        State key_state = state() & State::Disabled;

        if (uint8_t(map[i].control) & uint8_t(KeyboardControl::Disabled))
            key_state = key_state | State::Disabled;

        if (uint8_t(map[i].control) & uint8_t(KeyboardControl::Checked))
            key_state = key_state | State::Checked;

        if (selected_ == i)
            key_state = key_state | (state() & (State::Focused | State::FocusKey | State::Edited));

        if (pressed_ == i)
            key_state = key_state | (state() & State::Pressed);

        const uint8_t    opa = mixed_opacity(style_value_for_state(StyleProperty::Opacity, Part::Items, key_state).number, draw_opacity());
        FillDescriptor   fill;
        BorderDescriptor border;
        TextDescriptor   text;

        if (!background_gradient(fill.gradient, Part::Items, key_state)) {
            layer.set_clip(saved);
            return false;
        }

        fill.color = style_value_for_state(StyleProperty::BgColor, Part::Items, key_state).color;
        fill.opacity = mixed_opacity(style_value_for_state(StyleProperty::BgOpacity, Part::Items, key_state).number, opa);
        fill.radius = style_value_for_state(StyleProperty::Radius, Part::Items, key_state).number;
        border.color = style_value_for_state(StyleProperty::BorderColor, Part::Items, key_state).color;
        border.opacity = mixed_opacity(style_value_for_state(StyleProperty::BorderOpacity, Part::Items, key_state).number, opa);
        border.width = style_value_for_state(StyleProperty::BorderWidth, Part::Items, key_state).number;
        border.radius = fill.radius;

        const int32_t sides = style_value_for_state(StyleProperty::BorderSide, Part::Items, key_state).number;

        if (sides < 0 || (unsigned(sides) & ~15U)) {
            layer.set_clip(saved);
            return false;
        }

        border.sides = BorderSide(sides);

        if (!layer.set_clip(panel) || !layer.fill(bounds, fill) || !layer.border(bounds, border)) {
            layer.set_clip(saved);
            return false;
        }

        text.text = map[i].text;
        text.font = static_cast<const Font *>(style_value_for_state(StyleProperty::TextFont, Part::Items, key_state).pointer);
        text.color = style_value_for_state(StyleProperty::TextColor, Part::Items, key_state).color;
        text.opacity = mixed_opacity(style_value_for_state(StyleProperty::TextOpacity, Part::Items, key_state).number, opa);
        text.letter_space = style_value_for_state(StyleProperty::TextLetterSpace, Part::Items, key_state).number;
        text.line_space = style_value_for_state(StyleProperty::TextLineSpace, Part::Items, key_state).number;
        text.align = TextAlign::Center;
        text.wrap = false;

        const int32_t left = style_value_for_state(StyleProperty::PadLeft, Part::Items, key_state).number;
        const int32_t right = style_value_for_state(StyleProperty::PadRight, Part::Items, key_state).number;
        const int32_t top = style_value_for_state(StyleProperty::PadTop, Part::Items, key_state).number;
        const int32_t bottom = style_value_for_state(StyleProperty::PadBottom, Part::Items, key_state).number;

        if (left < 0 || right < 0 || top < 0 || bottom < 0 || left > coord_max || right > coord_max || top > coord_max || bottom > coord_max) {
            layer.set_clip(saved);
            return false;
        }

        Area text_area = { bounds.x1 + left, bounds.y1 + top, bounds.x2 - right, bounds.y2 - bottom };
        Size size;

        if (*text.text && !text_area.empty()) {
            if (!measure_text(text, text_area.width(), size)) {
                layer.set_clip(saved);
                return false;
            }

            text_area.y1 += max(0, (text_area.height() - size.height) / 2);

            if (!layer.set_clip(clip) || !layer.text(text_area, text)) {
                layer.set_clip(saved);
                return false;
            }
        }
    }

    layer.set_clip(saved);
    return true;
}

} // namespace lacon
