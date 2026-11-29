/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/widgets/dropdown/lv_dropdown.c: root-owned list, selection/keyboard state,
 * list positioning, hit-to-option mapping and clipped selected-row drawing.
 * No animation, RTL, encoder, custom symbols or static-options ownership mode. */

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

#include "dropdown.hpp"
#include "label.hpp"
#include "input/pointer_input.hpp"
#include "core/math.hpp"
#include <cstring>
#include <new>

namespace lacon {

class DropdownList : public Object {
  public:
    class Text : public Label {
      public:
        explicit Text(DropdownList *parent) noexcept
            : Label(parent) {
        }

        bool on_draw(Layer &layer) const noexcept override {
            return Label::on_draw(layer) && static_cast<const DropdownList *>(parent())->draw_selection(layer);
        }
    };

    DropdownList(Object *root, Dropdown &owner) noexcept
        : Object(root), owner_(&owner) {
        set_hidden(true);
        set_ignore_layout(true);
        set_clickable(true);
        set_scroll_direction(ScrollDirection::Vertical);
        text_ = new (std::nothrow) Text(this);
        if (text_)
            text_->set_long_mode(LabelLongMode::Clip);
    }

    ~DropdownList() noexcept override {
        if (owner_) {
            owner_->list_ = nullptr;
            owner_->close();
        }
    }

    bool prepare(const Font &font) noexcept {
        const int32_t left = content_space(BorderSide::Left), right = content_space(BorderSide::Right);
        const int32_t top = content_space(BorderSide::Top), bottom = content_space(BorderSide::Bottom);

        if (left < 0 || right < 0 || top < 0 || bottom < 0)
            return false;

        if (!set_local_style(StyleProperty::TextFont, &font) || !text_->set_text(owner_->options()))
            return false;

        const int32_t spacing = style_value(StyleProperty::TextLineSpace).number;

        if (spacing < 0 || int64_t(font.line_height()) + spacing > coord_max)
            return false;
        unit_ = font.line_height() + spacing;

        Size measured;

        if (!text_->text_size(measured))
            return false;

        const int64_t full_width = int64_t(measured.width) + left + right;
        const int64_t full_height = int64_t(measured.height) + top + bottom;
        const Area    screen = parent()->area(), button = owner_->area();

        if (screen.empty() || !screen.intersects(button) || full_width > coord_max || full_height > coord_max)
            return false;

        const int32_t below = max(0, screen.y2 - button.y2);
        const int32_t above = max(0, button.y1 - screen.y1);
        const bool    upward = full_height > below && above > below;
        const int32_t h = min(int32_t(full_height), upward ? above : below);
        const int32_t w = min(max(owner_->width(), int32_t(full_width)), screen.width());

        if (h <= top + bottom || w <= left + right)
            return false;

        const int32_t x = clamp(button.x1, screen.x1, screen.x2 - w + 1);
        const int32_t y = upward ? button.y1 - h : button.y2 + 1;

        // Geometry changes are silent; scrolling is dispatched only after open commits.

        if (!set_size(w, h) || !set_absolute_position(x, y) ||
            !text_->set_size(w - left - right, measured.height) || !text_->set_position(0, 0))
            return false;

        pressed_ = UINT32_MAX;
        return true;
    }

    bool reveal() noexcept {
        // LVGL position_to_selected: place selected row at the top, bounded by extent.

        const int64_t offset = int64_t(owner_->selected_) * unit_;

        return scroll_to(0, int32_t(offset > coord_max ? coord_max : offset));
    }

    uint32_t row(int32_t y) const noexcept {
        const int32_t spacing = style_value(StyleProperty::TextLineSpace).number;
        const int64_t relative = int64_t(y) - text_->area().y1 + spacing / 2;
        const int64_t index = relative / unit_;

        return index < 0 ? 0 : index >= owner_->count_ ? owner_->count_ - 1
                                                       : uint32_t(index);
    }

    bool draw_selection(Layer &layer) const noexcept {
        const uint32_t index = pressed_ == UINT32_MAX ? owner_->selected_ : pressed_;
        const int32_t  spacing = style_value(StyleProperty::TextLineSpace).number;
        const int64_t  y = int64_t(text_->area().y1) + int64_t(index) * unit_ - spacing / 2;
        const Area     saved = layer.clip();

        // Intersect before narrowing; scrolling can put the row outside pixel range.

        const int64_t bottom = y + unit_ - 1;

        if (saved.empty() || y > saved.y2 || bottom < saved.y1)
            return true;

        const Area row_area = { text_->area().x1, int32_t(y < coord_min ? coord_min : y), text_->area().x2, int32_t(bottom > coord_max ? coord_max : bottom) };
        Area       clip;

        if (!saved.intersect(row_area, clip))
            return true;

        layer.set_clip(clip);

        TextDescriptor d;

        d.text = text_->text();
        d.font = static_cast<const Font *>(style_value(StyleProperty::TextFont).pointer);
        d.letter_space = style_value(StyleProperty::TextLetterSpace).number;
        d.line_space = spacing;
        d.wrap = false;
        d.align = TextAlign(style_value(StyleProperty::TextAlign).number);
        d.color = style_value(StyleProperty::TextColor, Part::Selected).color;
        d.opacity = uint8_t(clamp(style_value(StyleProperty::TextOpacity, Part::Selected).number, 0, 255));
        if (draw_opacity() < 253)
            d.opacity = uint8_t((uint32_t(d.opacity) * draw_opacity()) >> 8);

        const bool result = draw_part(layer, row_area, Part::Selected) && layer.text(text_->area(), d);

        layer.set_clip(saved);
        return result;
    }

    void on_event(Event &event) noexcept override {
        Object::on_event(event);

        if (event.stopped())
            return;

        if (!owner_->is_open() || (owner_->state() & State::Disabled) != State::Default)
            return;

        auto *input = static_cast<PointerInput *>(event.param());

        if (event.code() == EventCode::Pressed && input) {
            pressed_ = row(input->point().y);
            invalidate();
        } else if (event.code() == EventCode::ScrollBegin || event.code() == EventCode::PressLost) {
            pressed_ = UINT32_MAX;
            invalidate();
        } else if (event.code() == EventCode::Released && input && !input->scrolling()) {
            owner_->accept(row(input->point().y), true);

            // ValueChanged may have destroyed both this list and its owner.
        }
    }

    Dropdown *owner_;
    Text     *text_ = nullptr;
    int32_t   unit_ = 1;
    uint32_t  pressed_ = UINT32_MAX;
};

Dropdown::Dropdown(Object *parent) noexcept
    : Object(parent) {
    set_clickable(true);
}

Dropdown::~Dropdown() noexcept {
    if (list_) {
        list_->owner_ = nullptr;
        delete list_;
    }

    delete[] options_;
    delete[] selected_text_;
}

bool Dropdown::set_options(const char *options) noexcept {
    if (!options)
        options = "";

    const std::size_t length = std::strlen(options);

    if (length >= std::size_t(PTRDIFF_MAX) || length >= UINT32_MAX)
        return false;

    char    *copy = nullptr, *selected = nullptr;
    uint32_t count = 0;

    if (length) {
        std::size_t line_length = 0, longest = 0;

        count = 1;

        for (const char *p = options;; ++p) {
            if (*p == '\n' || !*p) {
                if (line_length > longest)
                    longest = line_length;
                line_length = 0;

                if (!*p)
                    break;
                ++count;
            } else
                ++line_length;
        }

        copy = new (std::nothrow) char[length + 1];
        selected = new (std::nothrow) char[longest + 1];
        if (!copy || !selected) {
            delete[] copy;
            delete[] selected;
            return false;
        }

        std::memcpy(copy, options, length + 1);
    }

    close();
    delete[] options_;
    delete[] selected_text_;
    options_ = copy;
    selected_text_ = selected;
    count_ = count;
    original_ = 0;
    select(0);

    return true;
}

void Dropdown::select(uint32_t index) noexcept {
    selected_ = index;
    if (count_) {
        const char *start = options_;

        for (uint32_t i = 0; i < index; ++i)
            start = std::strchr(start, '\n') + 1;

        const char       *end = std::strchr(start, '\n');
        const std::size_t length = end ? std::size_t(end - start) : std::strlen(start);

        std::memcpy(selected_text_, start, length);
        selected_text_[length] = 0;
    }

    invalidate();
    if (list_)
        list_->invalidate();
}

bool Dropdown::set_selected(uint32_t index) noexcept {
    if (index >= count_)
        return false;

    close();
    original_ = index;
    select(index);
    return true;
}

bool Dropdown::set_font(const Font &font) noexcept {
    if (!font.valid() || !set_local_style(StyleProperty::TextFont, &font))
        return false;

    close();
    return true;
}

Object *Dropdown::list() noexcept {
    if (list_)
        return list_;

    if (!parent())
        return nullptr;

    Object *root = parent();

    while (root->parent())
        root = root->parent();

    auto *popup = new (std::nothrow) DropdownList(root, *this);

    if (!popup)
        return nullptr;

    if (!popup->text_) {
        popup->owner_ = nullptr;
        delete popup;
        return nullptr;
    }
    list_ = popup;
    return list_;
}

bool Dropdown::is_open() const noexcept {
    return list_ && !list_->hidden();
}

bool Dropdown::open() noexcept {
    if (is_open())
        return true;

    if (!count_)
        return false;

    for (Object *p = this; p; p = p->parent()) {
        if (p->hidden() || (p->state() & State::Disabled) != State::Default)
            return false;
    }

    const auto *font = static_cast<const Font *>(style_value(StyleProperty::TextFont).pointer);

    if (!font || !font->valid() || !update_layout() || !list() || !list_->prepare(*font))
        return false;

    original_ = selected_;
    list_->move_before(nullptr);
    list_->set_hidden(false);
    set_state(state() | State::Checked);
    return list_->reveal(); // Scroll callbacks may destroy this widget; no access afterwards.
}

void Dropdown::close() noexcept {
    if (list_)
        list_->set_hidden(true);

    set_state(State(uint16_t(state()) & ~uint16_t(State::Checked)));
    select(original_);
}

void Dropdown::accept(uint32_t index, bool pointer) noexcept {
    const bool changed = original_ != index;

    original_ = index;
    close();
    if (pointer || changed)
        send_event(EventCode::ValueChanged);
}

void Dropdown::on_event(Event &event) noexcept {
    Object::on_event(event);

    if (event.stopped())
        return;

    if (event.code() == EventCode::Defocused || event.code() == EventCode::Cancel) {
        close();
        return;
    }
    if ((state() & State::Disabled) != State::Default)
        return;

    if (event.code() == EventCode::Key) {
        const Key key = Key(event.key());

        if (key == Key::Escape)
            close();
        else if (key == Key::Down || key == Key::Right || key == Key::Up || key == Key::Left) {
            if (!is_open()) {
                open();
                return;
            }

            uint32_t index = selected_;

            if ((key == Key::Down || key == Key::Right) && index + 1 < count_)
                ++index;
            else if ((key == Key::Up || key == Key::Left) && index)
                --index;

            select(index);
            list_->reveal();
        }
    } else if (event.code() == EventCode::Released) {
        const auto *input = static_cast<const PointerInput *>(event.param());

        if (input && input->scrolling())
            return;

        if (is_open())
            accept(selected_, false);
        else
            open();
    }
}

bool Dropdown::on_draw(Layer &layer) const noexcept {
    if (!Object::on_draw(layer))
        return false;

    const int32_t left = content_space(BorderSide::Left), right = content_space(BorderSide::Right);
    const int32_t top = content_space(BorderSide::Top), bottom = content_space(BorderSide::Bottom);

    if (left < 0 || right < 0 || top < 0 || bottom < 0)
        return false;

    Area box = area();

    box.x1 += left;
    box.x2 -= right;
    box.y1 += top;
    box.y2 -= bottom;

    if (box.empty())
        return true;

    TextDescriptor d;

    d.font = static_cast<const Font *>(style_value(StyleProperty::TextFont).pointer);
    if (!d.font || !d.font->valid())
        return false;

    d.text = selected_text();
    d.color = style_value(StyleProperty::TextColor).color;
    d.opacity = uint8_t(clamp(style_value(StyleProperty::TextOpacity).number, 0, 255));
    if (draw_opacity() < 253)
        d.opacity = uint8_t((uint32_t(d.opacity) * draw_opacity()) >> 8);
    d.letter_space = style_value(StyleProperty::TextLetterSpace).number;
    d.align = TextAlign(style_value(StyleProperty::TextAlign).number);
    d.wrap = false;
    box.y1 += max(0, (box.height() - d.font->line_height()) / 2);

    const int32_t symbol_width = min(box.width(), d.font->line_height());
    Area          text = box;

    text.x2 -= symbol_width;
    if (!text.empty() && !layer.text(text, d))
        return false;

    box.x1 = box.x2 - symbol_width + 1;
    d.text = is_open() ? "^" : "v";
    d.align = TextAlign::Center;
    return layer.text(box, d);
}

} // namespace lacon
