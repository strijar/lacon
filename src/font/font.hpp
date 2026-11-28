// FreeType-only font resource. LVGL provenance and MIT notice: font.cpp.
#ifndef LACON_FONT_FONT_HPP
#define LACON_FONT_FONT_HPP

#include <stdint.h>

struct FT_LibraryRec_;
struct FT_FaceRec_;

namespace lacon {

struct Glyph {
    int32_t        advance = 0;
    int32_t        width = 0;
    int32_t        height = 0;
    int32_t        offset_x = 0;
    int32_t        offset_y = 0; // Bitmap bottom relative to baseline, as in LVGL.
    const uint8_t *bitmap = nullptr;
    int32_t        pitch = 0; // Signed byte step from the top row to the next row.
};

// Owns a FreeType library and one face at a fixed pixel size. Single thread.
// Construction and glyph loading allocate inside FreeType; failures are reported.
// No global cache, fallback chain, bitmap-font format or synthetic styling.

class Font {
  public:
    // Scalable Unicode font, face index 0, pixel size 1..4096; check valid().

    explicit Font(const char *path, uint32_t pixel_size) noexcept;
    ~Font() noexcept;
    Font(const Font &) = delete;
    Font &operator=(const Font &) = delete;
    Font(Font &&) = delete;
    Font &operator=(Font &&) = delete;

    bool valid() const noexcept {
        return face_ != nullptr;
    }

    int32_t line_height() const noexcept {
        return line_height_;
    }

    int32_t base_line() const noexcept {
        return base_line_;
    }

    // Metrics/kerning use LVGL's FreeType rounding. Missing characters use .notdef.
    // Rasterization produces grayscale A8; no color/LCD glyphs or shaping.
    // Bitmap is borrowed until the next glyph() call on this Font (including
    // metrics-only calls). Consume it immediately; never retain it in draw tasks.
    // Metrics-only calls return advance; bitmap fields remain zero.
    // False leaves result unchanged. Control characters < 0x20 have zero metrics.

    bool glyph(uint32_t codepoint, uint32_t next, Glyph &result, bool rasterize = false) const noexcept;

  private:
    FT_LibraryRec_ *library_ = nullptr;
    FT_FaceRec_    *face_ = nullptr;
    int32_t         line_height_ = 0;
    int32_t         base_line_ = 0;
};

} // namespace lacon
#endif
