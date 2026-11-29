/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/misc/lv_style.h, lv_style.c; src/core/lv_obj_style.h, lv_obj_style.c. */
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

#include <new>

namespace lacon {

struct Object::StyleEntry {
    const Style  *style;
    StyleSelector selector;
    bool          local;
};

static bool valid_part(Part part) noexcept {
    const uint8_t value = uint8_t(part);

    return value <= uint8_t(Part::Cursor) || (value >= uint8_t(Part::CustomFirst) && value < uint8_t(Part::Any));
}

static bool valid_state(State state) noexcept {
    // LVGL 9.5 reserves bits 1, 10 and 11.
    return (uint16_t(state) & ~uint16_t(0xf3fd)) == 0;
}

static bool valid_selector(StyleSelector selector) noexcept {
    return valid_part(selector.part) && valid_state(selector.state);
}

static bool equal_selector(StyleSelector a, StyleSelector b) noexcept {
    return a.part == b.part && a.state == b.state;
}

bool Object::set_state(State state) noexcept {
    if (!valid_state(state))
        return false;

    invalidate();
    state_ = state;
    invalidate();
    return true;
}

bool Object::insert_style(const Style *style, StyleSelector selector, bool local) noexcept {
    if (style_count_ == 63)
        return false;

    auto *entries = new (std::nothrow) StyleEntry[unsigned(style_count_) + 1];

    if (!entries)
        return false;

    // Local entries precede all shared entries. New shared entries go first
    // within their group, matching lv_obj_add_style/get_local_style.
    unsigned pos = 0;

    while (pos < style_count_ && styles_[pos].local)
        ++pos;

    for (unsigned i = 0; i < pos; ++i)
        entries[i] = styles_[i];

    entries[pos] = { style, selector, local };

    for (unsigned i = pos; i < style_count_; ++i)
        entries[i + 1] = styles_[i];

    invalidate();
    delete[] styles_;
    styles_ = entries;
    ++style_count_;
    invalidate();

    return true;
}

bool Object::add_style(const Style &style, StyleSelector selector) noexcept {
    if (!valid_selector(selector))
        return false;

    unsigned pos = 0;

    while (pos < style_count_ && styles_[pos].local)
        ++pos;

    for (unsigned i = pos; i < style_count_; ++i) {
        if (styles_[i].style == &style && equal_selector(styles_[i].selector, selector)) {
            invalidate();

            const StyleEntry entry = styles_[i];

            for (unsigned j = i; j > pos; --j)
                styles_[j] = styles_[j - 1];

            styles_[pos] = entry;
            invalidate();
            return true;
        }
    }

    return insert_style(&style, selector, false);
}

uint8_t Object::remove_style(const Style *style, StyleSelector selector) noexcept {
    invalidate();

    unsigned dest = 0;
    uint8_t  removed = 0;

    for (unsigned i = 0; i < style_count_; ++i) {
        const StyleEntry entry = styles_[i];
        const bool       matches = (!style || entry.style == style) &&
                             (selector.part == Part::Any || selector.part == entry.selector.part) &&
                             (selector.state == State::Any || selector.state == entry.selector.state);

        if (matches) {
            if (entry.local)
                delete entry.style;
            ++removed;
        } else {
            styles_[dest++] = entry;
        }
    }

    style_count_ = uint8_t(dest);
    if (style_count_ == 0) {
        delete[] styles_;
        styles_ = nullptr;
    }

    if (removed)
        invalidate();
    return removed;
}

void Object::release_styles() noexcept {
    remove_style();
}

bool Object::set_local_style(StyleProperty property, int32_t value, StyleSelector selector) noexcept {
    return style_property_type(property) == StyleValueType::Number && set_local_style_value(property, StyleValue(value), selector);
}

bool Object::set_local_style(StyleProperty property, Color value, StyleSelector selector) noexcept {
    return style_property_type(property) == StyleValueType::Color && set_local_style_value(property, StyleValue(value), selector);
}

bool Object::set_local_style(StyleProperty property, const void *value, StyleSelector selector) noexcept {
    return style_property_type(property) == StyleValueType::Pointer && set_local_style_value(property, StyleValue(value), selector);
}

bool Object::set_local_style_value(StyleProperty property, StyleValue value, StyleSelector selector) noexcept {
    if (!valid_selector(selector))
        return false;

    for (unsigned i = 0; i < style_count_; ++i) {
        if (styles_[i].local && equal_selector(styles_[i].selector, selector)) {
            invalidate();
            if (!const_cast<Style *>(styles_[i].style)->set_value(property, value))
                return false;

            invalidate();
            return true;
        }
    }

    auto *style = new (std::nothrow) Style;

    if (!style)
        return false;

    if (!style->set_value(property, value) || !insert_style(style, selector, true)) {
        delete style;
        return false;
    }

    return true;
}

bool Object::remove_local_style(StyleProperty property, StyleSelector selector) noexcept {
    for (unsigned i = 0; i < style_count_; ++i) {
        if (styles_[i].local && equal_selector(styles_[i].selector, selector)) {
            auto *style = const_cast<Style *>(styles_[i].style);

            invalidate();
            if (!style->remove(property))
                return false;

            invalidate();
            if (style->size() == 0)
                remove_style(style, selector);
            return true;
        }
    }

    return false;
}

bool Object::get_local_style(StyleProperty property, StyleValue &value, StyleSelector selector) const noexcept {
    for (unsigned i = 0; i < style_count_; ++i) {
        if (styles_[i].local && equal_selector(styles_[i].selector, selector)) {
            return styles_[i].style->get(property, value);
        }
    }

    return false;
}

bool Object::find_style_core(StyleProperty property, StyleValue &value, Part part, State state) const noexcept {
    int best_weight = -1;

    for (unsigned i = 0; i < style_count_; ++i) {
        const StyleEntry &entry = styles_[i];

        if (entry.selector.part != part)
            continue;

        const uint16_t required = uint16_t(entry.selector.state);

        if ((required & ~uint16_t(state)) != 0 || int(required) <= best_weight)
            continue;

        if (!entry.style->get(property, value))
            continue;

        if (required == uint16_t(state))
            return true;

        best_weight = required;
    }

    return best_weight >= 0;
}

bool Object::find_style_for_state(StyleProperty property, StyleValue &value, Part part, State state) const noexcept {
    if (!valid_part(part) || style_property_type(property) == StyleValueType::Invalid)
        return false;

    if (find_style_core(property, value, part, state))
        return true;

    const bool inherited = (uint8_t(style_property_flags(property)) & uint8_t(StylePropertyFlag::Inheritable)) != 0;

    if (!inherited)
        return false;

    if (part != Part::Main && find_style_core(property, value, Part::Main, state))
        return true;

    for (const Object *ancestor = parent_; ancestor; ancestor = ancestor->parent_) {
        if (ancestor->find_style_core(property, value, Part::Main, ancestor->state_))
            return true;
    }

    return false;
}

bool Object::find_style_value(StyleProperty property, StyleValue &value, Part part) const noexcept {
    return find_style_for_state(property, value, part, state_);
}

StyleValue Object::style_value_for_state(StyleProperty property, Part part, State state) const noexcept {
    StyleValue value;

    return find_style_for_state(property, value, part, state) ? value : style_default_value(property);
}

StyleValue Object::style_value(StyleProperty property, Part part) const noexcept {
    StyleValue value;

    if (find_style_value(property, value, part))
        return value;

    return style_default_value(property);
}

} // namespace lacon
