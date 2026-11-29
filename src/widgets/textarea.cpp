/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * widgets/textarea/lv_textarea.c (one-line edits, Key, cursor visibility/drawing),
 * widgets/label/lv_label.c (letter position/hit) and misc/lv_text.c (byte spans).
 * Uses existing text tasks directly; no extra child object is needed for one line.
 * No multiline, selection, password, placeholder, insert filters or animations. */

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

#include "textarea.hpp"
#include "core/text_private.hpp"
#include "core/math.hpp"
#include "draw/draw_label_private.hpp"
#include "input/pointer_input.hpp"
#include <cstring>
#include <new>

namespace lacon {

Textarea::Textarea(Object *parent) noexcept
    : Object(parent) {
    set_clickable(true);
}

Textarea::~Textarea() noexcept {
    delete[] text_;
}

bool Textarea::set_font(const Font &font) noexcept {
    return font.valid() && set_local_style(StyleProperty::TextFont, &font);
}

void Textarea::set_cursor_position(uint32_t position) noexcept {
    position = position > length_ ? length_ : position;
    if (position == cursor_)
        return;
    cursor_ = position;
    invalidate();
}

std::size_t Textarea::byte_position(uint32_t position) const noexcept {
    std::size_t byte = 0;

    for (uint32_t i = 0; i < position; ++i)
        text_next(text(), byte);

    return byte;
}

bool Textarea::replace(uint32_t first, uint32_t last, const char *insert) noexcept {
    if (!insert)
        insert = "";

    std::size_t byte = 0, added_bytes = 0;
    uint32_t    added_chars = 0;

    while (insert[byte]) {
        const std::size_t start = byte;
        uint32_t          c;

        if (!text_next_valid(insert, byte, c))
            return false;

        if (c == '\r' || c == '\n')
            continue;
        if (c < 32 || (c >= 127 && c < 160) || added_chars == UINT32_MAX)
            return false;
        added_bytes += byte - start;
        ++added_chars;
    }

    const std::size_t begin = byte_position(first), end = byte_position(last);
    const std::size_t old_size = std::strlen(text());
    const std::size_t kept = old_size - (end - begin);

    if (added_bytes > std::size_t(PTRDIFF_MAX) - 1 - kept ||
        uint64_t(length_ - (last - first)) + added_chars > UINT32_MAX)
        return false;

    if (first == last && !added_bytes)
        return true;

    char *copy = new (std::nothrow) char[kept + added_bytes + 1];

    if (!copy)
        return false;

    std::memcpy(copy, text(), begin);

    std::size_t write = begin;

    byte = 0;

    while (insert[byte]) {
        const std::size_t start = byte;
        const uint32_t    c = text_next(insert, byte);

        if (c == '\r' || c == '\n')
            continue;
        std::memcpy(copy + write, insert + start, byte - start);
        write += byte - start;
    }

    std::memcpy(copy + write, text() + end, old_size - end + 1);

    const bool changed = std::strcmp(copy, text()) != 0;

    delete[] text_;
    text_ = copy;
    length_ = length_ - (last - first) + added_chars;
    cursor_ = first + added_chars;
    invalidate();
    return !changed || send_event(EventCode::ValueChanged);
}

bool Textarea::set_text(const char *value) noexcept {
    return replace(0, length_, value);
}

bool Textarea::add_text(const char *value) noexcept {
    return replace(cursor_, cursor_, value);
}

bool Textarea::delete_char() noexcept {
    return !cursor_ || replace(cursor_ - 1, cursor_, "");
}

bool Textarea::delete_char_forward() noexcept {
    return cursor_ == length_ || replace(cursor_, cursor_ + 1, "");
}

bool Textarea::descriptor(TextDescriptor &d) const noexcept {
    d.text = text();
    d.font = static_cast<const Font *>(style_value(StyleProperty::TextFont).pointer);
    d.color = style_value(StyleProperty::TextColor).color;
    d.opacity = uint8_t(clamp(style_value(StyleProperty::TextOpacity).number, 0, 255));
    if (draw_opacity() < 253)
        d.opacity = uint8_t((uint32_t(d.opacity) * draw_opacity()) >> 8);
    d.letter_space = style_value(StyleProperty::TextLetterSpace).number;
    d.wrap = false;
    return text_descriptor_valid(d);
}

bool Textarea::advance(const TextDescriptor &d, std::size_t &byte, int32_t &width) const noexcept {
    const uint32_t c = text_next(text(), byte);
    std::size_t    next_byte = byte;
    const uint32_t next = text_next(text(), next_byte);
    Glyph          glyph;

    if (!d.font->glyph(c, next, glyph))
        return false;

    const int64_t step = int64_t(glyph.advance) + (glyph.advance > 0 ? d.letter_space : 0);

    if (step < 0 || step > coord_max)
        return false;
    width = int32_t(step);
    return true;
}

bool Textarea::geometry(TextDescriptor &d, Area &content, int32_t &cursor_x, int32_t &offset) const noexcept {
    if (!descriptor(d))
        return false;

    const int32_t left = content_space(BorderSide::Left), right = content_space(BorderSide::Right);
    const int32_t top = content_space(BorderSide::Top), bottom = content_space(BorderSide::Bottom);

    if (left < 0 || right < 0 || top < 0 || bottom < 0)
        return false;
    content = area();
    content.x1 += left;
    content.x2 -= right;
    content.y1 += top;
    content.y2 -= bottom;
    cursor_x = 0;
    offset = 0;
    if (content.empty())
        return true;

    std::size_t byte = 0;
    int64_t     x = 0;

    for (uint32_t i = 0; i < cursor_; ++i) {
        int32_t step;

        if (!advance(d, byte, step))
            return false;
        x += step;
        if (x > coord_max)
            return false;
    }

    cursor_x = int32_t(x);

    // LVGL one-line scroll_to_cursor: reserve one font height to the right.

    offset = max(0, cursor_x - content.width() + min(content.width(), d.font->line_height()));
    return true;
}

void Textarea::place_cursor(Point point) noexcept {
    TextDescriptor d;
    Area           content;
    int32_t        cursor_x, offset;

    if (!geometry(d, content, cursor_x, offset) || content.empty())
        return;

    const int64_t hit = int64_t(point.x) - content.x1 + offset;
    std::size_t   byte = 0;
    int64_t       x = 0;
    uint32_t      index = 0;

    // LVGL label hit testing: pick the nearest insertion point within a glyph.

    while (index < length_) {
        int32_t step;

        if (!advance(d, byte, step))
            return;
        if (hit < x + (step + 1) / 2)
            break;
        x += step;
        ++index;
    }

    set_cursor_position(index);
}

void Textarea::on_event(Event &event) noexcept {
    Object::on_event(event);

    if (event.stopped() || (state() & State::Disabled) != State::Default)
        return;
    if (event.code() == EventCode::Pressed && event.param()) {
        place_cursor(static_cast<PointerInput *>(event.param())->point());
        return;
    }
    if (event.code() != EventCode::Key)
        return;

    const uint32_t key = event.key();

    if (key == uint32_t(Key::Left))
        set_cursor_position(cursor_ ? cursor_ - 1 : 0);
    else if (key == uint32_t(Key::Right))
        set_cursor_position(cursor_ < length_ ? cursor_ + 1 : length_);
    else if (key == uint32_t(Key::Home))
        set_cursor_position(0);
    else if (key == uint32_t(Key::End))
        set_cursor_position(length_);
    else if (key == uint32_t(Key::Backspace))
        delete_char();
    else if (key == uint32_t(Key::Delete))
        delete_char_forward();
    else if (key == uint32_t(Key::Enter))
        send_event(EventCode::Ready);
    else if (key >= 32 && !(key >= 127 && key < 160)) {
        char utf8[5];

        if (text_encode(key, utf8))
            add_text(utf8);
    }

    // All callback-producing branches end here: the owner may have been deleted.
}

bool Textarea::on_draw(Layer &layer) const noexcept {
    if (!Object::on_draw(layer))
        return false;

    TextDescriptor d;
    Area           content;
    int32_t        cursor_x, offset;

    if (!geometry(d, content, cursor_x, offset))
        return false;

    if (content.empty())
        return true;

    Area       clip;
    const Area saved = layer.clip();

    if (!saved.intersect(content, clip))
        return true;

    const int64_t x = int64_t(content.x1) - offset;

    if (x < coord_min)
        return false;

    Area text_area = content;

    text_area.x1 = int32_t(x);
    layer.set_clip(clip);

    bool result = layer.text(text_area, d);

    if (result && (state() & State::Focused) != State::Default && (state() & State::Disabled) == State::Default) {
        Area caret = content;

        caret.x1 = int32_t(x + cursor_x);

        const int32_t width = clamp(style_value(StyleProperty::Width, Part::Cursor).number, 1, content.width());

        caret.x2 = min(content.x2, caret.x1 + width - 1);
        caret.y2 = min(content.y2, caret.y1 + d.font->line_height() - 1);
        result = draw_part(layer, caret, Part::Cursor);
    }

    layer.set_clip(saved);
    return result;
}

} // namespace lacon
