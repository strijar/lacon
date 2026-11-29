/* Adapted from LVGL src/misc/lv_text.c (e69930b): UTF-8 iteration and encoding.
 * Strict scalar validation is added at editable-text/device boundaries. */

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

#include "text_private.hpp"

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

bool text_next_valid(const char *text, std::size_t &offset, uint32_t &value) noexcept {
    const std::size_t start = offset;

    value = text_next(text, offset);

    const std::size_t bytes = offset - start;

    return value && value <= 0x10ffff && !(value >= 0xd800 && value <= 0xdfff) &&
           ((bytes == 1 && value < 0x80) || (bytes == 2 && value >= 0x80) ||
            (bytes == 3 && value >= 0x800) || (bytes == 4 && value >= 0x10000));
}

unsigned text_encode(uint32_t value, char output[5]) noexcept {
    if (!value || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff))
        return 0;

    unsigned size = value < 0x80 ? 1 : value < 0x800 ? 2
                                   : value < 0x10000 ? 3
                                                     : 4;

    output[size] = 0;

    if (size == 1)
        output[0] = char(value);
    else {
        for (unsigned i = size - 1; i; --i) {
            output[i] = char(0x80 | (value & 0x3f));
            value >>= 6;
        }

        output[0] = char((size == 2 ? 0xc0 : size == 3 ? 0xe0
                                                       : 0xf0) |
                         value);
    }
    return size;
}

} // namespace lacon
