/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/libs/freetype/lv_freetype.c, lv_freetype_glyph.c, lv_freetype_image.c.
 * Preserves pixel sizing, metrics, kerning, raster mode and glyph placement.
 * Direct synchronous face access replaces optional cache/lock infrastructure. */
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

#include "font.hpp"

#if LACON_USE_FREETYPE
#include <ft2build.h>
#include FT_FREETYPE_H
#include <climits>
#endif

namespace lacon {

Font::Font(const char *path, uint32_t pixel_size) noexcept {
#if LACON_USE_FREETYPE
    // Bound resource requests; this is a font pixel size, not an Object size.

    if (!path || !*path || pixel_size == 0 || pixel_size > 4096)
        return;

    if (FT_Init_FreeType(&library_))
        return;

    if (FT_New_Face(library_, path, 0, &face_))
        return;

    if (!FT_IS_SCALABLE(face_) || FT_Select_Charmap(face_, FT_ENCODING_UNICODE) ||
        FT_Set_Pixel_Sizes(face_, 0, pixel_size)) {
        FT_Done_Face(face_);
        face_ = nullptr;
        return;
    }

    line_height_ = int32_t(face_->size->metrics.height >> 6);
    base_line_ = -int32_t(face_->size->metrics.descender >> 6);

    if (line_height_ <= 0) {
        FT_Done_Face(face_);
        face_ = nullptr;
    }
#else
    (void) path;
    (void) pixel_size;
#endif
}

Font::~Font() noexcept {
    delete[] bitmap_buffer_;

#if LACON_USE_FREETYPE
    if (face_)
        FT_Done_Face(face_);

    if (library_)
        FT_Done_FreeType(library_);
#endif
}

bool Font::glyph(uint32_t codepoint, uint32_t next, Glyph &result, bool rasterize) const noexcept {
    if (!valid())
        return false;

    if (bitmap_font_)
        return bitmap_glyph(codepoint, next, result, rasterize);

#if LACON_USE_FREETYPE
    Glyph glyph;

    if (codepoint < 0x20) {
        result = glyph;
        return true;
    }

    const FT_UInt  index = FT_Get_Char_Index(face_, codepoint);
    const FT_Int32 flags = FT_LOAD_NO_AUTOHINT | FT_LOAD_NO_BITMAP |
                           (rasterize ? FT_LOAD_RENDER | FT_LOAD_TARGET_NORMAL : FT_LOAD_COMPUTE_METRICS);

    if (FT_Load_Glyph(face_, index, flags))
        return false;

    const FT_GlyphSlot slot = face_->glyph;

    glyph.advance = int32_t(slot->advance.x >> 6);

    if (next >= 0x20 && FT_HAS_KERNING(face_)) {
        FT_Vector kerning;

        if (FT_Get_Kerning(face_, index, FT_Get_Char_Index(face_, next), FT_KERNING_DEFAULT, &kerning))
            return false;
        glyph.advance += int32_t(kerning.x >> 6);
    }

    if (rasterize) {
        const FT_Bitmap &bitmap = slot->bitmap;

        if (bitmap.width > INT32_MAX || bitmap.rows > INT32_MAX ||
            (bitmap.width && bitmap.rows && (bitmap.pixel_mode != FT_PIXEL_MODE_GRAY || bitmap.num_grays != 256)))
            return false;

        glyph.width = int32_t(bitmap.width);
        glyph.height = int32_t(bitmap.rows);
        glyph.offset_x = slot->bitmap_left;
        glyph.offset_y = slot->bitmap_top - glyph.height;
        glyph.bitmap = bitmap.buffer;
        glyph.pitch = bitmap.pitch;
    }

    result = glyph;
    return true;
#else
    return false;
#endif
}

} // namespace lacon
