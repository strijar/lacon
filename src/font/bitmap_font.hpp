// LVGL fmt_txt data model; provenance and MIT notice: bitmap_font.cpp.
#ifndef LACON_FONT_BITMAP_FONT_HPP
#define LACON_FONT_BITMAP_FONT_HPP

#include <stddef.h>
#include <stdint.h>

namespace lacon {

// Native C++ descriptions of lv_font_conv tables, not an lv_font_t ABI.
// Glyph 0 is reserved. Bitmap indices are nondecreasing byte offsets.

struct BitmapGlyph {
    uint32_t bitmap_index;
    uint32_t advance; // LVGL unsigned 28.4 (pixels * 16).
    uint16_t width;
    uint16_t height;
    int16_t  offset_x;
    int16_t  offset_y; // Bitmap bottom relative to baseline.
};

enum class FontCmapType {
    Format0Full,
    SparseFull,
    Format0Tiny,
    SparseTiny
};

struct FontCmap {
    uint32_t        range_start;
    uint16_t        range_length;
    uint16_t        glyph_id_start;
    const uint16_t *unicode_list;     // Sorted relative codepoints; list_length entries.
    const void     *glyph_id_offsets; // Format0Full: uint8_t[range_length]; SparseFull: uint16_t[list_length].
    uint16_t        list_length;
    FontCmapType    type;
};

struct FontKernPairs {
    const void   *glyph_ids; // Sorted (left, right) pairs; uint8_t or uint16_t[2 * count].
    const int8_t *values;    // count entries, signed 4.4.
    uint32_t      count;
    bool          wide_ids; // true: uint16_t IDs, false: uint8_t IDs.
};

struct FontKernClasses {
    const int8_t  *values;        // left_count * right_count entries, signed 4.4.
    const uint8_t *left_mapping;  // glyph_count entries; 0 means no class.
    const uint8_t *right_mapping; // glyph_count entries; 0 means no class.
    uint8_t        left_count;
    uint8_t        right_count;
};

enum class FontBitmapFormat {
    Plain,
    Compressed,
    CompressedNoPrefilter
};

// Immutable, borrowed, compiled-in tables. All pointers must address arrays of
// the declared lengths. Font borrows this descriptor too; keep everything alive
// until Font is destroyed. No binary-file parsing or LVGL header dependency.

struct BitmapFontData {
    const uint8_t         *bitmap;
    size_t                 bitmap_size;
    const BitmapGlyph     *glyphs;
    uint32_t               glyph_count;
    const FontCmap        *cmaps;
    uint16_t               cmap_count;
    const FontKernPairs   *kern_pairs; // nullptr or pairs; do not specify both kinds.
    const FontKernClasses *kern_classes;
    uint16_t               kern_scale; // LVGL 12.4; 16 means 1.0.
    uint8_t                bpp;        // Plain: 1/2/4/8; compressed: 2/3/4, as in LVGL.
    FontBitmapFormat       format;
    uint8_t                stride; // Plain row alignment in bytes: 0 (bit-packed), 1/4/8/16/32/64.
    int32_t                line_height;
    int32_t                base_line;
};

} // namespace lacon
#endif
