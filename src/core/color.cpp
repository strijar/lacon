/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79: src/misc/lv_color.h, lv_color.c and lv_color_op.c. */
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

#include "color.hpp"
#include "math.hpp"

namespace lacon {

static_assert(sizeof(Color) == 3, "RGB888 must occupy three bytes");
static_assert(sizeof(Color32) == 4, "ARGB8888 must occupy four bytes");

Color Color::rgb(uint8_t red, uint8_t green, uint8_t blue) noexcept {
    return { blue, green, red };
}

Color Color::hex(uint32_t value) noexcept {
    return rgb((value >> 16) & 0xff, (value >> 8) & 0xff, value & 0xff);
}

Color Color::from_rgb565(uint16_t value) noexcept {
    // Match lv_color16_to_color: shift, without replication of the low bits.
    return rgb(((value >> 11) & 0x1f) << 3, ((value >> 5) & 0x3f) << 2, (value & 0x1f) << 3);
}

uint32_t Color::to_rgb888() const noexcept {
    return (uint32_t(red) << 16) | (uint32_t(green) << 8) | blue;
}

uint16_t Color::to_rgb565() const noexcept {
    return ((red & 0xf8) << 8) | ((green & 0xfc) << 3) | (blue >> 3);
}

uint32_t Color::to_xrgb8888() const noexcept {
    return 0xff000000U | to_rgb888();
}

uint8_t Color::luminance() const noexcept {
    return (77U * red + 151U * green + 28U * blue) >> 8;
}

Color32 Color32::from_color(Color color, uint8_t alpha) noexcept {
    return { color.blue, color.green, color.red, alpha };
}

Color32 Color32::from_argb8888(uint32_t value) noexcept {
    return from_color(Color::hex(value), value >> 24);
}

uint32_t Color32::to_argb8888() const noexcept {
    return (uint32_t(alpha) << 24) | color().to_rgb888();
}

Color Color32::color() const noexcept {
    return Color::rgb(red, green, blue);
}

void Color32::premultiply() noexcept {
    if (alpha == opacity_cover) {
        return;
    }

    red = (uint16_t(red) * alpha) >> 8;
    green = (uint16_t(green) * alpha) >> 8;
    blue = (uint16_t(blue) * alpha) >> 8;
}

uint8_t bits_per_pixel(ColorFormat format) noexcept {
    switch (format) {
        case ColorFormat::RGB565:
            return 16;

        case ColorFormat::RGB888:
            return 24;

        case ColorFormat::XRGB8888:
        case ColorFormat::ARGB8888:
            return 32;

        case ColorFormat::A8:
            return 8;
    }

    return 0;
}

uint8_t bytes_per_pixel(ColorFormat format) noexcept {
    return (bits_per_pixel(format) + 7) >> 3;
}

bool has_alpha(ColorFormat format) noexcept {
    return format == ColorFormat::ARGB8888 || format == ColorFormat::A8;
}

Color mix(Color foreground, Color background, uint8_t weight) noexcept {
    return Color::rgb(
        divide_255(uint32_t(foreground.red) * weight + uint32_t(background.red) * (255 - weight)),
        divide_255(uint32_t(foreground.green) * weight + uint32_t(background.green) * (255 - weight)),
        divide_255(uint32_t(foreground.blue) * weight + uint32_t(background.blue) * (255 - weight))
    );
}

} // namespace lacon
