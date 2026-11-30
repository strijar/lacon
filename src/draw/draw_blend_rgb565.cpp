/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/draw/sw/blend/lv_draw_sw_blend_to_rgb565.c (color/image normal blend,
 * lv_color_24_16_mix), src/misc/lv_color.c (lv_color_16_16_mix).
 * Scalar paths only. memcpy word access permits unaligned buffers/odd stride.
 */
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

#include "draw_private.hpp"
#include <cstring>

namespace lacon {

ColorFormat render_target_format() noexcept {
    return ColorFormat::RGB565;
}

bool render_target_supported(ColorFormat format) noexcept {
    return format == ColorFormat::RGB565;
}

static uint16_t mix16(uint16_t foreground, uint16_t background, uint8_t opacity) noexcept {
    if (opacity == 255 || foreground == background)
        return foreground;
    if (!opacity)
        return background;

    const uint32_t weight = (uint32_t(opacity) + 4) >> 3;
    const uint32_t bg = (uint32_t(background) | (uint32_t(background) << 16)) & 0x7e0f81f;
    const uint32_t fg = (uint32_t(foreground) | (uint32_t(foreground) << 16)) & 0x7e0f81f;
    const uint32_t result = ((((fg - bg) * weight) >> 5) + bg) & 0x7e0f81f;

    return uint16_t(result >> 16) | uint16_t(result);
}

static void solid_pixel(uint8_t *destination, uint16_t color, uint8_t opacity) noexcept {
    if (!opacity)
        return;

    if (opacity == 255) {
        std::memcpy(destination, &color, sizeof(color));
        return;
    }

    uint16_t background;

    std::memcpy(&background, destination, sizeof(background));

    const uint16_t result = mix16(color, background, opacity);

    std::memcpy(destination, &result, sizeof(result));
}

// LVGL lv_color_24_16_mix, distinct from the 5-bit-opacity solid-color path.
static void image_pixel(uint8_t *destination, Color color, uint8_t opacity) noexcept {
    if (!opacity)
        return;

    uint16_t result = color.to_rgb565();

    if (opacity != 255) {
        uint16_t background;

        std::memcpy(&background, destination, sizeof(background));

        const uint32_t inverse = 255 - opacity;

        const uint32_t red = (((color.red >> 3) * opacity + ((background >> 11) & 31) * inverse) << 3) & 0xf800;
        const uint32_t green = (((color.green >> 2) * opacity + ((background >> 5) & 63) * inverse) >> 3) & 0x07e0;
        const uint32_t blue = ((color.blue >> 3) * opacity + (background & 31) * inverse) >> 8;

        result = uint16_t(red + green + blue);
    }

    std::memcpy(destination, &result, sizeof(result));
}

void blend_mask_row(DrawBuffer &buffer, const Area &bounds, int32_t x, int32_t y, const uint8_t *mask, int32_t length, Color color) noexcept {
    uint8_t       *pixel = buffer.pixel(uint32_t(x - bounds.x1), uint32_t(y - bounds.y1));
    const uint16_t color16 = color.to_rgb565();

    for (int32_t i = 0; i < length; ++i)
        solid_pixel(pixel + size_t(i) * 2, color16, mask[i]);
}

void blend_gradient_row(DrawBuffer &buffer, const Area &bounds, int32_t x, int32_t y, const uint8_t *mask, int32_t length, const Color32 *colors) noexcept {
    uint8_t *pixel = buffer.pixel(uint32_t(x - bounds.x1), uint32_t(y - bounds.y1));

    for (int32_t i = 0; i < length; ++i) {
        const uint8_t alpha = colors[i].alpha >= 253 ? mask[i] : uint8_t(uint32_t(mask[i]) * colors[i].alpha >> 8);

        image_pixel(pixel + size_t(i) * 2, colors[i].color(), alpha);
    }
}

void blend_fill(DrawBuffer &buffer, const Area &bounds, const DrawTask &task, Color color, uint8_t opacity) noexcept {
    Area clip;

    if (!task.area.intersect(task.clip, clip))
        return;

    const uint16_t color16 = color.to_rgb565();
    const uint8_t  alpha = opacity >= 253 ? 255 : opacity;
    const int32_t  width = clip.width();

    for (int32_t y = clip.y1; y <= clip.y2; ++y) {
        uint8_t *pixel = buffer.pixel(uint32_t(clip.x1 - bounds.x1), uint32_t(y - bounds.y1));

        for (int32_t x = 0; x < width; ++x)
            solid_pixel(pixel + size_t(x) * 2, color16, alpha);
    }
}

void blend_glyph(DrawBuffer &buffer, const Area &bounds, const Area &clip, const Glyph &glyph, int64_t left, int64_t top, Color color, uint8_t opacity) noexcept {
    if (!glyph.bitmap || !glyph.width || !glyph.height)
        return;

    const int64_t right = left + glyph.width - 1;
    const int64_t bottom = top + glyph.height - 1;

    if (right < clip.x1 || left > clip.x2 || bottom < clip.y1 || top > clip.y2)
        return;

    const int32_t  x1 = int32_t(left < clip.x1 ? clip.x1 : left);
    const int32_t  y1 = int32_t(top < clip.y1 ? clip.y1 : top);
    const int32_t  x2 = int32_t(right > clip.x2 ? clip.x2 : right);
    const int32_t  y2 = int32_t(bottom > clip.y2 ? clip.y2 : bottom);
    const uint16_t color16 = color.to_rgb565();

    for (int32_t y = y1; y <= y2; ++y) {
        const uint8_t *mask = glyph.bitmap + (y - top) * glyph.pitch + (x1 - left);
        uint8_t       *pixel = buffer.pixel(uint32_t(x1 - bounds.x1), uint32_t(y - bounds.y1));

        for (int32_t x = x1; x <= x2; ++x) {
            const uint8_t alpha = opacity >= 253 ? *mask : uint8_t(uint32_t(*mask) * opacity >> 8);

            solid_pixel(pixel, color16, alpha);
            ++mask;
            pixel += 2;
        }
    }
}

void blend_image(DrawBuffer &buffer, const Area &bounds, const DrawTask &task) noexcept {
    const DrawBuffer &source = *task.image.source;
    const bool        source_alpha = source.format() == ColorFormat::ARGB8888;
    const uint8_t     bytes = bytes_per_pixel(source.format());
    const uint8_t     opacity = task.image.opacity;

    for (int32_t y = task.clip.y1; y <= task.clip.y2; ++y) {
        const uint8_t *src = source.pixel(uint32_t(task.clip.x1 - task.area.x1), uint32_t(y - task.area.y1));
        uint8_t       *dst = buffer.pixel(uint32_t(task.clip.x1 - bounds.x1), uint32_t(y - bounds.y1));

        for (int32_t x = task.clip.x1; x <= task.clip.x2; ++x) {
            const uint8_t alpha = source_alpha ? (opacity >= 253 ? src[3] : uint8_t(uint32_t(src[3]) * opacity >> 8)) : (opacity >= 253 ? 255 : opacity);

            image_pixel(dst, { src[0], src[1], src[2] }, alpha);
            src += bytes;
            dst += 2;
        }
    }
}

} // namespace lacon
