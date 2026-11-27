// Adapted from LVGL src/misc/lv_color.h; provenance and MIT notice: color.cpp.
#ifndef LACON_CORE_COLOR_HPP
#define LACON_CORE_COLOR_HPP

#include <stdint.h>

namespace lacon {

constexpr uint8_t opacity_transparent = 0;
constexpr uint8_t opacity_cover = 255;

// LVGL RGB888 storage order: B, G, R. Use factories for RGB argument order.
struct Color {
    uint8_t blue = 0;
    uint8_t green = 0;
    uint8_t red = 0;

    static Color rgb(uint8_t red, uint8_t green, uint8_t blue) noexcept;
    static Color hex(uint32_t rgb) noexcept; // 0xRRGGBB; high byte ignored.
    static Color from_rgb565(uint16_t rgb) noexcept;

    uint32_t to_rgb888() const noexcept;
    uint16_t to_rgb565() const noexcept;
    uint32_t to_xrgb8888() const noexcept; // 0xffRRGGBB, matching lv_color_to_u32.
    uint8_t  luminance() const noexcept;
};

// LVGL ARGB8888 byte order: B, G, R, A; straight alpha unless premultiplied.
// RGB565 is represented by an explicit uint16_t word, without C++ bitfields.
struct Color32 {
    uint8_t blue = 0;
    uint8_t green = 0;
    uint8_t red = 0;
    uint8_t alpha = 0;

    static Color32 from_color(Color color, uint8_t alpha = opacity_cover) noexcept;
    static Color32 from_argb8888(uint32_t argb) noexcept;
    uint32_t       to_argb8888() const noexcept;
    Color          color() const noexcept;
    void           premultiply() noexcept; // LVGL's endpoint handling and >> 8 rounding.
};

enum class ColorFormat {
    RGB565,
    RGB888,
    XRGB8888,
    ARGB8888,
    A8
};

uint8_t bits_per_pixel(ColorFormat format) noexcept;
uint8_t bytes_per_pixel(ColorFormat format) noexcept;
bool    has_alpha(ColorFormat format) noexcept;

// Scalar RGB interpolation, not a pixel-buffer compositor.
// weight 255 selects foreground; 0 selects background. LVGL rounding offset = 0.
Color mix(Color foreground, Color background, uint8_t weight) noexcept;

} // namespace lacon

#endif // LACON_CORE_COLOR_HPP
