/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * widgets/textarea/lv_textarea.c (edits, password masking, Key, cursor visibility/drawing),
 * widgets/label/lv_label.c (letter position/hit) and misc/lv_text.c (byte spans).
 * Uses existing text tasks and LVGL line breaking directly, without a child Label.
 * No selection, placeholder, insert filters, animations or timed password reveal. */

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
#include "keyboard.hpp"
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
    while (keyboards_)
        keyboards_->detach_textarea();

    delete[] text_;
    delete[] mask_;
}

bool Textarea::set_font(const Font &font) noexcept {
    if (!font.valid() || !set_local_style(StyleProperty::TextFont, &font))
        return false;

    preferred_x_ = -1;
    return true;
}

bool Textarea::set_one_line(bool enabled) noexcept {
    if (!text_editable())
        return false;

    if (enabled == one_line_)
        return true;

    if (enabled && std::strchr(text(), '\n'))
        return false;

    one_line_ = enabled;
    preferred_x_ = -1;
    invalidate();

    return true;
}

bool Textarea::set_password_mode(bool enabled) noexcept {
    if (!text_editable())
        return false;

    if (enabled == password_)
        return true;

    char *mask = nullptr;

    if (enabled) {
        if (uint64_t(length_) + 1 > uint64_t(PTRDIFF_MAX))
            return false;
        mask = new (std::nothrow) char[std::size_t(length_) + 1];
        if (!mask)
            return false;

        std::memset(mask, '*', length_);
        mask[length_] = 0;
    }

    delete[] mask_;
    mask_ = mask;
    password_ = enabled;
    preferred_x_ = -1;
    invalidate();

    return true;
}

void Textarea::set_cursor_position(uint32_t position) noexcept {
    preferred_x_ = -1;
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

bool Textarea::replace(uint32_t first, uint32_t last, const char *insert, bool notify) noexcept {
    if (!insert)
        insert = "";

    std::size_t byte = 0, added_bytes = 0;
    uint32_t    added_chars = 0;

    while (insert[byte]) {
        const std::size_t start = byte;
        uint32_t          c;

        if (!text_next_valid(insert, byte, c))
            return false;

        if (c == '\r' || c == '\n') {
            if (one_line_)
                continue;
            if (c == '\r' && insert[byte] == '\n')
                ++byte;
            ++added_bytes;
            if (added_chars == UINT32_MAX)
                return false;
            ++added_chars;
            continue;
        }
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

        if (c == '\r' || c == '\n') {
            if (one_line_)
                continue;
            if (c == '\r' && insert[byte] == '\n')
                ++byte;
            copy[write++] = '\n';
            continue;
        }
        std::memcpy(copy + write, insert + start, byte - start);
        write += byte - start;
    }

    std::memcpy(copy + write, text() + end, old_size - end + 1);

    const bool     changed = std::strcmp(copy, text()) != 0;
    const uint32_t new_length = length_ - (last - first) + added_chars;
    char          *mask = nullptr;

    if (password_) {
        mask = new (std::nothrow) char[std::size_t(new_length) + 1];
        if (!mask) {
            delete[] copy;
            return false;
        }
        std::memset(mask, '*', new_length);
        mask[new_length] = 0;
    }

    delete[] mask_;
    mask_ = mask;
    delete[] text_;
    text_ = copy;
    length_ = new_length;
    preferred_x_ = -1;
    cursor_ = first + added_chars;
    invalidate();
    return !notify || !changed || send_event(EventCode::ValueChanged);
}

bool Textarea::set_text_silent(const char *value) noexcept {
    return replace(0, length_, value, false);
}

bool Textarea::set_text(const char *value) noexcept {
    if (!text_editable())
        return false;

    return replace(0, length_, value);
}

bool Textarea::add_text(const char *value) noexcept {
    if (!text_editable())
        return false;

    return replace(cursor_, cursor_, value);
}

bool Textarea::delete_char() noexcept {
    if (!text_editable())
        return false;

    return !cursor_ || replace(cursor_ - 1, cursor_, "");
}

bool Textarea::delete_char_forward() noexcept {
    if (!text_editable())
        return false;

    return cursor_ == length_ || replace(cursor_, cursor_ + 1, "");
}

bool Textarea::descriptor(TextDescriptor &d) const noexcept {
    d.text = password_ ? mask_ : text();
    d.font = static_cast<const Font *>(style_value(StyleProperty::TextFont).pointer);
    d.color = style_value(StyleProperty::TextColor).color;
    d.opacity = uint8_t(clamp(style_value(StyleProperty::TextOpacity).number, 0, 255));
    if (draw_opacity() < 253)
        d.opacity = uint8_t((uint32_t(d.opacity) * draw_opacity()) >> 8);
    d.letter_space = style_value(StyleProperty::TextLetterSpace).number;
    d.line_space = style_value(StyleProperty::TextLineSpace).number;
    d.wrap = !one_line_;
    return text_descriptor_valid(d);
}

bool Textarea::advance(const TextDescriptor &d, std::size_t &byte, int32_t &width) const noexcept {
    const uint32_t c = text_next(d.text, byte);
    std::size_t    next_byte = byte;
    const uint32_t next = text_next(d.text, next_byte);
    Glyph          glyph;

    if (!d.font->glyph(c, next, glyph))
        return false;

    const int64_t step = int64_t(glyph.advance) + (glyph.advance > 0 ? d.letter_space : 0);

    if (step < 0 || step > coord_max)
        return false;
    width = int32_t(step);
    return true;
}

// Use exactly the renderer's line boundaries, including consumed wrap spaces.
bool Textarea::locate(const TextDescriptor &d, int32_t width, CursorGeometry &cursor) const noexcept {
    std::size_t target = 0;

    for (uint32_t i = 0; i < cursor_; ++i)
        text_next(d.text, target);

    std::size_t   start = 0;
    int64_t       y = 0;
    const int64_t unit = int64_t(d.font->line_height()) + d.line_space;

    if (unit > coord_max)
        return false;
    while (d.text[start]) {
        TextLine line;

        if (!text_line(d, d.text + start, width, line))
            return false;

        const std::size_t end = start + line.length;

        if (target < end || (!d.text[end] && d.text[end - 1] != '\n'))
            break;
        start = end;
        y += unit;
        if (y > coord_max)
            return false;
    }

    int64_t x = 0;

    while (start < target) {
        int32_t step;

        if (!advance(d, start, step))
            return false;
        x += step;
        if (x > coord_max)
            return false;
    }

    std::size_t next = target;
    uint32_t    letter = text_next(d.text, next);
    Glyph       glyph;

    if (!d.font->glyph(letter == 0 || letter == '\n' || letter == '\r' ? ' ' : letter, 0, glyph))
        return false;

    // LVGL refr_cursor_area: an end-of-line cursor may occupy the next line.

    if (!one_line_ && x + glyph.advance > int64_t(width) - 1) {
        x = 0;
        y += unit;

        if (letter) {
            target = next;
            letter = text_next(d.text, next);
        }

        if (!d.font->glyph(letter == 0 || letter == '\n' || letter == '\r' ? ' ' : letter, 0, glyph))
            return false;
    }

    if (y > coord_max)
        return false;

    cursor.position = { int32_t(x), int32_t(y) };
    cursor.byte = target;
    cursor.width = glyph.advance;
    return true;
}

bool Textarea::geometry(TextDescriptor &d, Area &content, CursorGeometry &cursor, Point &offset) const noexcept {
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
    cursor = {};
    offset = {};
    if (content.empty())
        return true;

    if (!locate(d, content.width(), cursor))
        return false;

    // LVGL cursor reveal, with no animation. Keep line width unchanged when wrapping.

    if (one_line_)
        offset.x = max(0, cursor.position.x - content.width() + min(content.width(), d.font->line_height()));

    offset.y = max(0, cursor.position.y - content.height() + min(content.height(), d.font->line_height()));
    return true;
}

bool Textarea::hit_position(const TextDescriptor &d, int32_t width, Point point, uint32_t &index) const noexcept {
    std::size_t   start = 0;
    uint32_t      first = 0;
    int64_t       y = 0;
    const int64_t unit = int64_t(d.font->line_height()) + d.line_space;

    if (unit > coord_max)
        return false;

    TextLine line;

    while (d.text[start]) {
        if (!text_line(d, d.text + start, width, line))
            return false;

        const std::size_t end = start + line.length;

        if (point.y < y + unit || (!d.text[end] && d.text[end - 1] != '\n'))
            break;

        while (start < end) {
            text_next(d.text, start);
            ++first;
        }

        y += unit;
        if (y > coord_max)
            return false;
    }

    if (!d.text[start]) {
        index = first;
        return true;
    }

    const std::size_t end = start + line.length;

    index = first;

    int64_t x = 0;

    while (start < end && d.text[start] != '\n') {
        int32_t step;

        if (!advance(d, start, step))
            return false;

        if (point.x < x + (step + 1) / 2)
            return true;
        x += step;
        ++index;
    }

    // A soft-wrap boundary belongs to the next visual line. Stay on this line
    // when clicking beyond its right edge or navigating vertically to a short row.

    if (start == end && d.text[end] && d.text[end - 1] != '\n' && index > first)
        --index;
    return true;
}

void Textarea::place_cursor(Point point) noexcept {
    TextDescriptor d;
    Area           content;
    CursorGeometry cursor;
    Point          offset;

    if (!geometry(d, content, cursor, offset) || content.empty())
        return;

    const int64_t x = int64_t(point.x) - content.x1 + offset.x;
    const int64_t y = int64_t(point.y) - content.y1 + offset.y;
    uint32_t      index;

    if (x < coord_min || x > coord_max || y < coord_min || y > coord_max)
        return;
    if (hit_position(d, content.width(), { int32_t(x), int32_t(y) }, index))
        set_cursor_position(index);
}

void Textarea::move_vertical(bool down) noexcept {
    if (one_line_)
        return;

    TextDescriptor d;
    Area           content;
    CursorGeometry cursor;
    Point          offset;
    Size           size;

    if (!geometry(d, content, cursor, offset) || content.empty() || !measure_text(d, content.width(), size))
        return;

    const int32_t unit = d.font->line_height() + d.line_space;
    const int64_t y = int64_t(cursor.position.y) + (down ? unit : -unit);

    if (y < 0 || y >= size.height)
        return;

    const int32_t goal = preferred_x_ < 0 ? cursor.position.x : preferred_x_;
    uint32_t      index;

    if (!hit_position(d, content.width(), { goal, int32_t(y) }, index))
        return;
    set_cursor_position(index);
    preferred_x_ = goal;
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
    else if (key == uint32_t(Key::Up))
        move_vertical(false);
    else if (key == uint32_t(Key::Down))
        move_vertical(true);
    else if (key == uint32_t(Key::Home))
        set_cursor_position(0);
    else if (key == uint32_t(Key::End))
        set_cursor_position(length_);
    else if (key == uint32_t(Key::Backspace))
        delete_char();
    else if (key == uint32_t(Key::Delete))
        delete_char_forward();
    else if (key == uint32_t(Key::Enter)) {
        if (one_line_)
            send_event(EventCode::Ready);
        else
            add_text("\n");
    } else if (key >= 32 && !(key >= 127 && key < 160)) {
        char utf8[5];

        if (text_encode(key, utf8))
            add_text(utf8);
    }

    // All callback-producing branches end here: the owner may have been deleted.
}

bool Textarea::draw_cursor(Layer &layer, const TextDescriptor &text, const CursorGeometry &cursor, Point origin) const noexcept {
    const int32_t border = style_value(StyleProperty::BorderWidth, Part::Cursor).number;
    const int64_t left = int64_t(style_value(StyleProperty::PadLeft, Part::Cursor).number) + border;
    const int64_t right = int64_t(style_value(StyleProperty::PadRight, Part::Cursor).number) + border;
    const int64_t top = int64_t(style_value(StyleProperty::PadTop, Part::Cursor).number) + border;
    const int64_t bottom = int64_t(style_value(StyleProperty::PadBottom, Part::Cursor).number) + border;
    const int64_t x = int64_t(origin.x) + cursor.position.x;
    const int64_t y = int64_t(origin.y) + cursor.position.y;
    const int64_t x1 = x - left - text.letter_space / 2;
    const int64_t y1 = y - top;
    const int64_t x2 = x + right + cursor.width - 1 + (int64_t(text.letter_space) + 1) / 2;
    const int64_t y2 = y + bottom + text.font->line_height() - 1;

    if (border < 0 || x1 < coord_min || x1 > coord_max || y1 < coord_min || y1 > coord_max ||
        x2 < coord_min || x2 > coord_max || y2 < coord_min || y2 > coord_max)
        return false;

    Area caret { int32_t(x1), int32_t(y1), int32_t(x2), int32_t(y2) };

    if (!draw_part(layer, caret, Part::Cursor))
        return false;

    TextDescriptor letter;

    letter.color = style_value(StyleProperty::TextColor, Part::Cursor).color;

    // Avoid painting antialiased glyphs twice for a transparent cursor.

    if (style_value(StyleProperty::BgOpacity, Part::Cursor).number <= 2 &&
        letter.color.to_rgb888() == text.color.to_rgb888())
        return true;

    std::size_t    end = cursor.byte;
    const uint32_t codepoint = text_next(text.text, end);

    if (!codepoint || codepoint == '\n' || codepoint == '\r')
        return true;

    std::memcpy(cursor_letter_, text.text + cursor.byte, end - cursor.byte);
    cursor_letter_[end - cursor.byte] = 0;
    letter.text = cursor_letter_;
    letter.font = static_cast<const Font *>(style_value(StyleProperty::TextFont, Part::Cursor).pointer);
    letter.opacity = uint8_t(clamp(style_value(StyleProperty::TextOpacity, Part::Cursor).number, 0, 255));
    if (draw_opacity() < 253)
        letter.opacity = uint8_t((uint32_t(letter.opacity) * draw_opacity()) >> 8);
    letter.wrap = false;

    // LVGL draws the scalar inside the cursor padding/border, without kerning.

    if (x1 + left < coord_min || x1 + left > coord_max || y < coord_min || y > coord_max)
        return false;

    caret.x1 = int32_t(x1 + left);
    caret.y1 = int32_t(y);
    return layer.text(caret, letter);
}

bool Textarea::on_draw(Layer &layer) const noexcept {
    if (!Object::on_draw(layer))
        return false;

    TextDescriptor d;
    Area           content;
    CursorGeometry cursor;
    Point          offset;

    if (!geometry(d, content, cursor, offset))
        return false;

    if (content.empty())
        return true;

    const int64_t x = int64_t(content.x1) - offset.x;
    const int64_t y = int64_t(content.y1) - offset.y;

    if (x < coord_min || y < coord_min)
        return false;

    Area       text_area = content;
    Area       clip;
    const Area saved = layer.clip();
    bool       result = true;

    text_area.x1 = int32_t(x);
    text_area.y1 = int32_t(y);

    if (saved.intersect(content, clip)) {
        layer.set_clip(clip);
        result = layer.text(text_area, d);
    }

    // Cursor padding can extend beyond the text content, as in LVGL DRAW_MAIN.

    if (result && (state() & State::Focused) != State::Default && (state() & State::Disabled) == State::Default &&
        saved.intersect(area(), clip)) {
        layer.set_clip(clip);
        result = draw_cursor(layer, d, cursor, { int32_t(x), int32_t(y) });
    }

    layer.set_clip(saved);
    return result;
}

} // namespace lacon
