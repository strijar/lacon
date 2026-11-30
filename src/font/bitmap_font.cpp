/* Adapted from LVGL 9.5 e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/font/fmt_txt/lv_font_fmt_txt.c/.h and lv_font_fmt_txt_private.h.
 * Unicode cmap search, pair/class kerning, alpha expansion, RLE and XOR rows.
 * Uses native descriptors and one owned scratch buffer, no global RLE state. */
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

#include "bitmap_font.hpp"
#include "font.hpp"
#include <cstdlib>
#include <climits>
#include <new>

namespace lacon {

static int unicode_compare(const void *key, const void *entry) noexcept {
    return int(*static_cast<const uint16_t *>(key)) - int(*static_cast<const uint16_t *>(entry));
}

static uint32_t glyph_id(const BitmapFontData &data, uint32_t letter) noexcept {
    if (!letter)
        return 0;

    for (uint16_t i = 0; i < data.cmap_count; ++i) {
        const FontCmap &map = data.cmaps[i];
        const uint32_t  relative = letter - map.range_start;

        if (relative >= map.range_length)
            continue;

        if (map.type == FontCmapType::Format0Tiny)
            return map.glyph_id_start + relative;

        if (map.type == FontCmapType::Format0Full) {
            const auto *offsets = static_cast<const uint8_t *>(map.glyph_id_offsets);

            if (!offsets[relative] && relative)
                continue; // LVGL format0 hole: try later maps.

            return map.glyph_id_start + offsets[relative];
        }

        const uint16_t key = uint16_t(relative);
        const auto    *found = static_cast<const uint16_t *>(std::bsearch(&key, map.unicode_list, map.list_length, sizeof(uint16_t), unicode_compare));

        if (!found)
            return 0;

        const size_t index = size_t(found - map.unicode_list);

        if (map.type == FontCmapType::SparseTiny)
            return uint32_t(map.glyph_id_start + index);

        return map.glyph_id_start + static_cast<const uint16_t *>(map.glyph_id_offsets)[index];
    }

    return 0;
}

struct KernKey {
    uint32_t left;
    uint32_t right;
};

static int pair8_compare(const void *key, const void *entry) noexcept {
    const auto &pair = *static_cast<const KernKey *>(key);
    const auto *ids = static_cast<const uint8_t *>(entry);

    return pair.left != ids[0] ? int(pair.left) - ids[0] : int(pair.right) - ids[1];
}

static int pair16_compare(const void *key, const void *entry) noexcept {
    const auto &pair = *static_cast<const KernKey *>(key);
    const auto *ids = static_cast<const uint16_t *>(entry);

    return pair.left != ids[0] ? int(pair.left) - ids[0] : int(pair.right) - ids[1];
}

static int8_t kern_value(const BitmapFontData &data, uint32_t left, uint32_t right) noexcept {
    if (!left || !right)
        return 0;

    if (data.kern_classes) {
        const FontKernClasses &kern = *data.kern_classes;
        const uint8_t          lc = kern.left_mapping[left];
        const uint8_t          rc = kern.right_mapping[right];

        return lc && rc ? kern.values[(lc - 1) * kern.right_count + rc - 1] : 0;
    }

    if (data.kern_pairs && data.kern_pairs->count) {
        const FontKernPairs &kern = *data.kern_pairs;
        const KernKey        key { left, right };
        const size_t         entry_size = kern.wide_ids ? 2 * sizeof(uint16_t) : 2;
        const void          *found = std::bsearch(&key, kern.glyph_ids, kern.count, entry_size, kern.wide_ids ? pair16_compare : pair8_compare);

        if (found) {
            const size_t index = (static_cast<const uint8_t *>(found) - static_cast<const uint8_t *>(kern.glyph_ids)) / entry_size;

            return kern.values[index];
        }
    }

    return 0;
}

static size_t row_stride(const BitmapFontData &data, uint16_t width) noexcept {
    const size_t bytes = (size_t(width) * data.bpp + 7) / 8;

    return data.stride ? (bytes + data.stride - 1) / data.stride * data.stride : 0;
}

// The caller supplies real arrays of declared lengths. Validate their metadata
// once, before accepting the borrowed font; bitmap streams are checked on decode.
static bool validate(const BitmapFontData &data, size_t &capacity) noexcept {
    if (!data.bitmap || !data.bitmap_size || !data.glyphs || data.glyph_count < 1 ||
        !data.cmaps || !data.cmap_count || data.line_height <= 0 || data.base_line < 0 || data.base_line > data.line_height ||
        (data.kern_pairs && data.kern_classes))
        return false;

    if (data.format == FontBitmapFormat::Plain) {
        if (data.bpp != 1 && data.bpp != 2 && data.bpp != 4 && data.bpp != 8)
            return false;

        if (data.stride != 0 && data.stride != 1 && data.stride != 4 && data.stride != 8 && data.stride != 16 && data.stride != 32 && data.stride != 64)
            return false;
    } else {
        if ((data.format != FontBitmapFormat::Compressed && data.format != FontBitmapFormat::CompressedNoPrefilter) ||
            (data.bpp != 2 && data.bpp != 3 && data.bpp != 4) || data.stride)
            return false;
    }

    capacity = 0;

    for (uint32_t i = 0; i < data.glyph_count; ++i) {
        const BitmapGlyph &glyph = data.glyphs[i];
        const size_t       end = i + 1 < data.glyph_count ? data.glyphs[i + 1].bitmap_index : data.bitmap_size;
        const uint64_t     pixels = uint64_t(glyph.width) * glyph.height;
        const uint64_t     needed = pixels + (data.format == FontBitmapFormat::Plain ? 0 : 2u * glyph.width);

        if (glyph.bitmap_index > end || end > data.bitmap_size || needed > SIZE_MAX)
            return false;

        if (data.format == FontBitmapFormat::Plain) {
            const uint64_t bytes = data.stride ? uint64_t(row_stride(data, glyph.width)) * glyph.height : (pixels * data.bpp + 7) / 8;

            if (bytes > end - glyph.bitmap_index)
                return false;
        }

        if (needed > capacity)
            capacity = size_t(needed);
    }

    for (uint16_t i = 0; i < data.cmap_count; ++i) {
        const FontCmap &map = data.cmaps[i];
        const bool      sparse = map.type == FontCmapType::SparseTiny || map.type == FontCmapType::SparseFull;
        const bool      full = map.type == FontCmapType::Format0Full || map.type == FontCmapType::SparseFull;

        if ((!sparse && map.type != FontCmapType::Format0Tiny && map.type != FontCmapType::Format0Full) ||
            !map.range_length || (sparse && !map.unicode_list) || (full && !map.glyph_id_offsets))
            return false;

        const uint32_t count = sparse ? map.list_length : map.range_length;

        for (uint32_t j = 0; j < count; ++j) {
            if (sparse && (map.unicode_list[j] >= map.range_length || (j && map.unicode_list[j - 1] >= map.unicode_list[j])))
                return false;

            const uint32_t offset = !full ? j : sparse ? static_cast<const uint16_t *>(map.glyph_id_offsets)[j]
                                                       : static_cast<const uint8_t *>(map.glyph_id_offsets)[j];

            if (uint32_t(map.glyph_id_start) + offset >= data.glyph_count)
                return false;
        }
    }

    if (data.kern_classes) {
        const FontKernClasses &kern = *data.kern_classes;

        if (!kern.values || !kern.left_mapping || !kern.right_mapping)
            return false;

        for (uint32_t i = 0; i < data.glyph_count; ++i) {
            if (kern.left_mapping[i] > kern.left_count || kern.right_mapping[i] > kern.right_count)
                return false;
        }
    }

    if (data.kern_pairs) {
        const FontKernPairs &kern = *data.kern_pairs;
        const size_t         pair_size = kern.wide_ids ? 4 : 2;
        uint32_t             previous_left = 0, previous_right = 0;

        if (kern.count && (!kern.glyph_ids || !kern.values || kern.count > SIZE_MAX / pair_size))
            return false;

        for (uint32_t i = 0; i < kern.count; ++i) {
            const size_t   index = size_t(i) * 2;
            const uint32_t left = kern.wide_ids ? static_cast<const uint16_t *>(kern.glyph_ids)[index] : static_cast<const uint8_t *>(kern.glyph_ids)[index];
            const uint32_t right = kern.wide_ids ? static_cast<const uint16_t *>(kern.glyph_ids)[index + 1] : static_cast<const uint8_t *>(kern.glyph_ids)[index + 1];

            if (left >= data.glyph_count || right >= data.glyph_count ||
                (i && (left < previous_left || (left == previous_left && right <= previous_right))))
                return false;

            previous_left = left;
            previous_right = right;
        }
    }

    return true;
}

// LVGL MSB-first bit extraction. Read the second byte only when bits cross it;
// the original implementation also reads it on an exact byte boundary.
static bool read_bits(const uint8_t *input, size_t size, uint64_t position, uint8_t count, uint8_t &value) noexcept {
    const uint64_t byte = position >> 3;
    const unsigned shift = unsigned(position & 7);

    if (byte >= size || (shift + count > 8 && byte + 1 >= size))
        return false;

    uint16_t bits = uint16_t(input[size_t(byte)]) << 8;

    if (shift + count > 8)
        bits |= input[size_t(byte) + 1];

    value = uint8_t((bits >> (16 - shift - count)) & ((1u << count) - 1));
    return true;
}

struct Rle {
    enum class State {
        Single,
        Repeated,
        Counter
    };

    const uint8_t *input;
    size_t         size;
    uint8_t        bpp;
    uint64_t       position = 0;
    uint8_t        previous = 0;
    uint8_t        count = 0;
    State          state = State::Single;
    bool           valid = true;

    uint8_t bits(uint8_t length) noexcept {
        uint8_t value = 0;

        valid = valid && read_bits(input, size, position, length, value);
        position += length;
        return value;
    }

    uint8_t next() noexcept {
        uint8_t result = 0;

        if (state == State::Single) {
            result = bits(bpp);

            if (position != bpp && previous == result) {
                count = 0;
                state = State::Repeated;
            }

            previous = result;
        } else if (state == State::Repeated) {
            const uint8_t value = bits(1);

            ++count;

            if (value) {
                result = previous;

                if (count == 11) {
                    count = bits(6);

                    if (count) {
                        state = State::Counter;
                    } else {
                        result = bits(bpp);
                        previous = result;
                        state = State::Single;
                    }
                }
            } else {
                result = bits(bpp);
                previous = result;
                state = State::Single;
            }
        } else {
            result = previous;
            --count;

            if (!count) {
                result = bits(bpp);
                previous = result;
                state = State::Single;
            }
        }

        return result;
    }
};

static uint8_t opacity(uint8_t value, uint8_t bpp) noexcept {
    static constexpr uint8_t opa3[] = { 0, 36, 73, 109, 146, 182, 218, 255 };

    if (bpp == 3)
        return opa3[value];

    return uint8_t(value * (255 / ((1u << bpp) - 1)));
}

static bool decode(const BitmapFontData &data, uint32_t id, uint8_t *buffer) noexcept {
    const BitmapGlyph &glyph = data.glyphs[id];
    const size_t       end = id + 1 < data.glyph_count ? data.glyphs[id + 1].bitmap_index : data.bitmap_size;
    const uint8_t     *input = data.bitmap + glyph.bitmap_index;
    const size_t       size = end - glyph.bitmap_index;

    if (data.format == FontBitmapFormat::Plain) {
        const size_t stride = row_stride(data, glyph.width);
        uint64_t     position = 0;

        for (uint32_t y = 0; y < glyph.height; ++y) {
            if (stride)
                position = uint64_t(y) * stride * 8;

            for (uint32_t x = 0; x < glyph.width; ++x) {
                uint8_t value;

                if (!read_bits(input, size, position, data.bpp, value))
                    return false;

                position += data.bpp;
                *buffer++ = opacity(value, data.bpp);
            }
        }
    } else {
        // LVGL selects the alpha table once per glyph, outside the pixel loop.
        static constexpr uint8_t opa2[] = { 0, 85, 170, 255 };
        static constexpr uint8_t opa3[] = { 0, 36, 73, 109, 146, 182, 218, 255 };
        static constexpr uint8_t opa4[] = { 0, 17, 34, 51, 68, 85, 102, 119, 136, 153, 170, 187, 204, 221, 238, 255 };
        const uint8_t *const     alpha = data.bpp == 2 ? opa2 : data.bpp == 3 ? opa3
                                                                              : opa4;
        Rle                      rle { input, size, data.bpp };
        uint8_t                 *previous = buffer + size_t(glyph.width) * glyph.height;
        uint8_t                 *line = previous + glyph.width;
        const bool               prefilter = data.format == FontBitmapFormat::Compressed;

        for (uint32_t y = 0; y < glyph.height; ++y) {
            for (uint32_t x = 0; x < glyph.width; ++x)
                line[x] = rle.next();

            if (!rle.valid)
                return false;

            for (uint32_t x = 0; x < glyph.width; ++x) {
                previous[x] = y && prefilter ? line[x] ^ previous[x] : line[x];
                *buffer++ = alpha[previous[x]];
            }
        }
    }

    return true;
}

Font::Font(const BitmapFontData &data) noexcept {
    size_t capacity;

    if (!validate(data, capacity))
        return;

    if (capacity) {
        bitmap_buffer_ = new (std::nothrow) uint8_t[capacity];

        if (!bitmap_buffer_)
            return;
    }

    bitmap_font_ = &data;
    line_height_ = data.line_height;
    base_line_ = data.base_line;
}

bool Font::bitmap_glyph(uint32_t codepoint, uint32_t next, Glyph &result, bool rasterize) const noexcept {
    const BitmapFontData &data = *bitmap_font_;
    const bool            tab = codepoint == '\t';
    const uint32_t        id = codepoint < 0x20 && !tab ? 0 : glyph_id(data, tab ? ' ' : codepoint);
    Glyph                 glyph;

    if (!id) {
        result = glyph;
        return true;
    }

    const BitmapGlyph &source = data.glyphs[id];
    const int32_t      kern = (int32_t(kern_value(data, id, glyph_id(data, next))) * data.kern_scale) >> 4;
    const int64_t      advance = int64_t(source.advance) * (tab ? 2 : 1) + kern;

    if (advance < 0 || (advance + 8) / 16 > INT32_MAX)
        return false;

    glyph.advance = int32_t((advance + 8) >> 4);
    glyph.width = source.width;
    glyph.height = source.height;
    glyph.offset_x = source.offset_x;
    glyph.offset_y = source.offset_y;

    if (rasterize) {
        glyph.pitch = source.width;

        if (source.width && source.height) {
            if (!decode(data, id, bitmap_buffer_))
                return false;

            glyph.bitmap = bitmap_buffer_;
        }
    }

    result = glyph;
    return true;
}

} // namespace lacon
