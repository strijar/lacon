/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/misc/lv_text.c and lv_text_private.h (UTF-8, word/line breaks, measurement).
 * Uses default LV_TXT_BREAK_CHARS and LV_TXT_LINE_BREAK_LONG_LEN=0.
 * Omits recolor commands, Bidi, shaping and mutable text attributes. */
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

#include "draw_label_private.hpp"
#include <cstring>

namespace lacon {

uint32_t text_next(const char *text, std::size_t &offset) noexcept {
    const uint8_t first = uint8_t(text[offset]);

    if (!first)
        return 0;
    ++offset;
    if (first < 0x80)
        return first;

    unsigned count;
    uint32_t value;

    if ((first & 0xe0) == 0xc0) {
        count = 1;
        value = first & 0x1f;
    } else if ((first & 0xf0) == 0xe0) {
        count = 2;
        value = first & 0x0f;
    } else if ((first & 0xf8) == 0xf0) {
        count = 3;
        value = first & 7;
    } else
        return 0;
    while (count--) {
        const uint8_t byte = uint8_t(text[offset]);

        if ((byte & 0xc0) != 0x80)
            return 0;
        value = (value << 6) | (byte & 0x3f);
        ++offset;
    }
    return value;
}

static bool single_word(uint32_t c) noexcept {
    return (c >= 0x4e00 && c <= 0x9fff) || (c >= 0xff01 && c <= 0xff5e) ||
           (c >= 0x3000 && c <= 0x303f) || (c >= 0x2e80 && c <= 0x2eff) ||
           (c >= 0x31c0 && c <= 0x31ef) || (c >= 0x3040 && c <= 0x30ff) ||
           (c >= 0xfe10 && c <= 0xfe1f) || (c >= 0xfe30 && c <= 0xfe4f);
}

// lv_text_get_next_word, with long-word redistribution disabled as in LVGL default.
static bool next_word(const TextDescriptor &d, const char *text, int64_t available, bool break_all, std::size_t &length, int64_t &width) noexcept {
    std::size_t i = 0, next_i = 0;
    uint32_t    letter = text_next(text, next_i);
    int64_t     current = 0;
    bool        overflow = false;
    unsigned    word_length = 0;

    length = 0;
    width = 0;
    while (text[i]) {
        std::size_t    following = next_i;
        const uint32_t next = text_next(text, following);
        Glyph          glyph;

        if (!d.font->glyph(letter, next, glyph))
            return false;
        ++word_length;
        current += glyph.advance;
        if (glyph.advance > 0)
            current += d.letter_space;
        if (!overflow && current - d.letter_space > available) {
            overflow = true;
            if (break_all) {
                length = i;
                return true;
            }
        }
        if (letter == '\n' || letter == '\r' ||
            (letter && letter < 128 && std::strchr(" ,.;:-_)]}", int(letter)))) {
            if (i == 0 && !overflow)
                width = current;
            --word_length;
            if (!overflow)
                length = (word_length == 0 || (letter == '\r' && next == '\n')) ? next_i : i;
            break;
        }
        if (single_word(letter) || single_word(next)) {
            if (!overflow) {
                width = current;
                length = next_i;
            }
            break;
        }
        if (!overflow)
            width = current;
        i = next_i;
        next_i = following;
        letter = next;
        length = i;
    }
    if (overflow) {
        width = 0;
        length = 0;
    }
    return true;
}

bool text_descriptor_valid(const TextDescriptor &d) noexcept {
    return d.text && d.font && d.font->valid() && d.letter_space >= 0 &&
           d.letter_space <= coord_max && d.line_space >= 0 && d.line_space <= coord_max &&

           uint8_t(d.align) <= uint8_t(TextAlign::Right);

}

bool text_line(const TextDescriptor &d, const char *text, int32_t width, TextLine &line) noexcept {
    std::size_t end = 0;
    bool        explicit_newline = false;

    if (!d.wrap) {
        while (text[end] && text[end] != '\n' && text[end] != '\r')
            ++end;
        if (text[end])
            ++end;
    } else {
        int64_t remaining = width;

        while (text[end] && remaining > 0) {
            std::size_t advance;
            int64_t     word_width;

            if (!next_word(d, text + end, remaining, end == 0, advance, word_width))
                return false;
            remaining -= word_width;
            if (!advance)
                break;
            end += advance;
            if (text[0] == '\n' || text[0] == '\r') {
                explicit_newline = true;
                break;
            }
            if (text[end] == '\n' || text[end] == '\r') {
                ++end;
                explicit_newline = true;
                break;
            }
        }
        if (!end && *text)
            text_next(text, end); // Even a glyph wider than the line makes progress.
        if (!explicit_newline)
            while (text[end] == ' ')
                ++end;
    }

    int64_t     measured = 0;
    std::size_t i = 0;

    while (i < end) {
        const uint32_t letter = text_next(text, i);
        std::size_t    next_i = i;
        const uint32_t next = text_next(text, next_i);
        Glyph          glyph;

        if (!d.font->glyph(letter, next, glyph))
            return false;

        if (glyph.advance > 0)
            measured += int64_t(glyph.advance) + d.letter_space;
        if (measured > int64_t(coord_max) + d.letter_space)
            return false;
    }
    if (measured > 0)
        measured -= d.letter_space;
    line = { end, int32_t(measured) };
    return true;
}

bool measure_text(const TextDescriptor &d, int32_t width, Size &result) noexcept {
    if (!text_descriptor_valid(d) || width < 0 || width > coord_max)
        return false;

    Size        size;
    const char *text = d.text;
    int64_t     height = 0;

    while (*text) {
        TextLine line;

        if (!text_line(d, text, width, line))
            return false;

        if (line.width > size.width)
            size.width = line.width;
        height += int64_t(d.font->line_height()) + d.line_space;
        if (height > int64_t(coord_max) + d.line_space)
            return false;
        text += line.length;
    }
    if (text != d.text && (text[-1] == '\n' || text[-1] == '\r'))
        height += int64_t(d.font->line_height()) + d.line_space;
    height = height ? height - d.line_space : d.font->line_height();
    if (height > coord_max)
        return false;
    size.height = int32_t(height);
    result = size;
    return true;
}

} // namespace lacon
