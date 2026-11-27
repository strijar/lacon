/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/draw/sw/lv_draw_sw.c, lv_draw_sw_fill.c, lv_draw_sw_line.c;
 * src/draw/sw/blend/lv_draw_sw_blend.c, lv_draw_sw_blend_to_rgb888.c,
 * lv_draw_sw_blend_to_argb8888.c; src/misc/lv_color_op.c (mix32). */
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
#include "core/math.hpp"

namespace lacon {

// LVGL lv_color_24_24_mix: RGB888/XRGB8888 use >>8, not divide_255.
static void mix_rgb(uint8_t *destination, Color color, uint8_t opacity) noexcept {
    const uint32_t inverse = 255 - opacity;

    destination[0] = uint8_t((uint32_t(color.blue) * opacity + destination[0] * inverse) >> 8);
    destination[1] = uint8_t((uint32_t(color.green) * opacity + destination[1] * inverse) >> 8);
    destination[2] = uint8_t((uint32_t(color.red) * opacity + destination[2] * inverse) >> 8);
}

// lv_color_32_32_mix / lv_color_mix32, without the repeated-color cache.
// Straight alpha; preserve LVGL's distinct rounding for ARGB destinations.
static void mix_argb(uint8_t *destination, Color color, uint8_t opacity) noexcept {
    if (destination[3] <= 2) {
        destination[0] = color.blue;
        destination[1] = color.green;
        destination[2] = color.red;
        destination[3] = opacity;
        return;
    }

    uint8_t alpha = destination[3];
    uint8_t ratio = opacity;

    if (alpha != 255) {
        alpha = uint8_t(255 - ((uint32_t(255 - opacity) * (255 - alpha)) >> 8));
        ratio = uint8_t(uint32_t(opacity) * 255 / alpha);
    }

    if (ratio >= 253) {
        destination[0] = color.blue;
        destination[1] = color.green;
        destination[2] = color.red;
    } else if (ratio > 2) {
        const uint32_t inverse = 255 - ratio;

        destination[0] = uint8_t(divide_255(uint32_t(color.blue) * ratio + destination[0] * inverse));
        destination[1] = uint8_t(divide_255(uint32_t(color.green) * ratio + destination[1] * inverse));
        destination[2] = uint8_t(divide_255(uint32_t(color.red) * ratio + destination[2] * inverse));
    }

    destination[3] = alpha;
}

// Simple no-mask, solid-color branches of lv_draw_sw_fill / lv_draw_sw_blend.
static void blend_fill(DrawBuffer &buffer, const Area &bounds, const DrawTask &task, Color color, uint8_t opacity) noexcept {
    Area clipped;

    if (!task.area.intersect(task.clip, clipped))
        return;

    const uint32_t x = uint32_t(clipped.x1 - bounds.x1);
    const uint32_t y = uint32_t(clipped.y1 - bounds.y1);
    const uint8_t  pixel_bytes = bytes_per_pixel(buffer.format());
    const bool     argb = buffer.format() == ColorFormat::ARGB8888;

    for (int32_t row = 0; row < clipped.height(); ++row) {
        uint8_t *pixel = buffer.pixel(x, y + uint32_t(row));

        for (int32_t column = 0; column < clipped.width(); ++column) {
            if (opacity >= 253) {
                pixel[0] = color.blue;
                pixel[1] = color.green;
                pixel[2] = color.red;
                if (pixel_bytes == 4)
                    pixel[3] = 255;
            } else if (argb) {
                mix_argb(pixel, color, opacity);
            } else {
                mix_rgb(pixel, color, opacity); // X byte unchanged for partial opacity.
            }
            pixel += pixel_bytes;
        }
    }
}

bool render_software(Layer &layer) noexcept {
    if (!layer.valid())
        return false;

    // Single draw unit, no asynchronous work: LVGL tasks execute in queue order.
    // The descriptor and clip belong to the task, never to the caller's stack.
    while (layer.head_) {
        DrawTask *task = layer.head_;

        switch (task->type) {
            case DrawTaskType::Fill:
                blend_fill(layer.buffer_, layer.bounds_, *task, task->fill.color, task->fill.opacity);
                break;

            case DrawTaskType::Line:
                // The axis-aligned LVGL line path is a filled rectangle with exact
                // endpoint/width bounds, computed when the line task was created.
                blend_fill(layer.buffer_, layer.bounds_, *task, task->line.color, task->line.opacity);
                break;
        }

        layer.head_ = task->next;
        delete task;
    }

    layer.tail_ = nullptr;
    return true;
}

} // namespace lacon
