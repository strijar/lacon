// FreeType and LVGL bitmap font resource. MIT notices: font.cpp, bitmap_font.cpp.
#ifndef LACON_FONT_FONT_HPP
#define LACON_FONT_FONT_HPP

#include <stdint.h>

struct FT_LibraryRec_;
struct FT_FaceRec_;

namespace lacon {

struct BitmapFontData;

struct Glyph {
    int32_t        advance = 0;
    int32_t        width = 0;
    int32_t        height = 0;
    int32_t        offset_x = 0;
    int32_t        offset_y = 0; // Bitmap bottom relative to baseline, as in LVGL.
    const uint8_t *bitmap = nullptr;
    int32_t        pitch = 0; // Signed byte step from the top row to the next row.
};

// A fixed-size FreeType face or borrowed LVGL bitmap tables. Single thread.
// No global cache, fallback chain or synthetic styling.

class Font {
  public:
    // Scalable Unicode font, face index 0, pixel size 1..4096; check valid().
    // With LACON_USE_FREETYPE=0 this constructor always produces !valid().

    explicit Font(const char *path, uint32_t pixel_size) noexcept;

    // Borrows the descriptor and all tables. Allocates one reusable A8/scratch
    // buffer in the constructor; glyph() does not allocate for bitmap fonts.
    // Check valid() for malformed metadata or allocation failure.

    explicit Font(const BitmapFontData &data) noexcept;
    ~Font() noexcept;
    Font(const Font &) = delete;
    Font &operator=(const Font &) = delete;
    Font(Font &&) = delete;
    Font &operator=(Font &&) = delete;

    bool valid() const noexcept {
        return face_ != nullptr || bitmap_font_ != nullptr;
    }

    int32_t line_height() const noexcept {
        return line_height_;
    }

    int32_t base_line() const noexcept {
        return base_line_;
    }

    // Metrics/kerning preserve LVGL rounding. FreeType allocates during loading;
    // missing characters use .notdef. Bitmap fonts skip missing characters with
    // zero advance (LVGL without placeholders); tabs use twice the space advance.
    // Rasterization produces grayscale A8; no color/LCD glyphs or shaping.
    // Bitmap is borrowed until the next glyph() call on this Font (including
    // metrics-only calls). Consume it immediately; never retain it in draw tasks.
    // Metrics-only calls return advance. Bitmap fonts also return exact width,
    // height and offsets without decoding; bitmap/pitch remain null/zero.
    // FreeType metrics-only calls leave the box zero (unknown until rasterized).
    // False leaves result unchanged. Other controls < 0x20 have zero metrics.

    bool glyph(uint32_t codepoint, uint32_t next, Glyph &result, bool rasterize = false) const noexcept;

  private:
    bool                  bitmap_glyph(uint32_t codepoint, uint32_t next, Glyph &result, bool rasterize) const noexcept;
    const BitmapFontData *bitmap_font_ = nullptr;
    uint8_t              *bitmap_buffer_ = nullptr;
    FT_LibraryRec_       *library_ = nullptr;
    FT_FaceRec_          *face_ = nullptr;
    int32_t               line_height_ = 0;
    int32_t               base_line_ = 0;
};

} // namespace lacon
#endif
