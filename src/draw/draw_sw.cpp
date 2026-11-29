/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/draw/sw/lv_draw_sw_img.c (untransformed image path);
 * src/draw/sw/lv_draw_sw.c, lv_draw_sw_fill.c, lv_draw_sw_line.c;
 * src/draw/sw/blend/lv_draw_sw_blend.c, lv_draw_sw_blend_to_rgb888.c,
 * lv_draw_sw_blend_to_argb8888.c; src/misc/lv_color_op.c (mix32);
 * src/draw/lv_draw_label.c, src/draw/sw/lv_draw_sw_letter.c (A8 glyphs). */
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
#include "draw_label_private.hpp"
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

void blend_mask_row(DrawBuffer &buffer, const Area &bounds, int32_t x, int32_t y, const uint8_t *mask, int32_t length, Color color) noexcept {
    uint8_t      *pixel = buffer.pixel(uint32_t(x - bounds.x1), uint32_t(y - bounds.y1));
    const uint8_t bytes = bytes_per_pixel(buffer.format());
    const bool    argb = buffer.format() == ColorFormat::ARGB8888;
    for (int32_t i = 0; i < length; ++i, pixel += bytes) {
        const uint8_t alpha = mask[i];
        if (!alpha)
            continue;
        if (alpha >= 253) {
            pixel[0] = color.blue;
            pixel[1] = color.green;
            pixel[2] = color.red;
            if (bytes == 4)
                pixel[3] = argb ? alpha : 255;
        } else if (argb) {
            if (alpha > 2 || pixel[3] <= 2)
                mix_argb(pixel, color, alpha);
        } else
            mix_rgb(pixel, color, alpha);
    }
}

void blend_gradient_row(DrawBuffer &buffer, const Area &bounds, int32_t x, int32_t y, const uint8_t *mask, int32_t length, const Color32 *colors) noexcept {
    uint8_t      *pixel = buffer.pixel(uint32_t(x - bounds.x1), uint32_t(y - bounds.y1));
    const uint8_t bytes = bytes_per_pixel(buffer.format());
    const bool    argb = buffer.format() == ColorFormat::ARGB8888;

    for (int32_t i = 0; i < length; ++i, pixel += bytes) {
        const Color   color = Color::rgb(colors[i].red, colors[i].green, colors[i].blue);
        const uint8_t alpha = colors[i].alpha >= 253 ? mask[i] : uint8_t(uint32_t(mask[i]) * colors[i].alpha >> 8);

        if (!alpha)
            continue;

        if (alpha >= 253) {
            pixel[0] = color.blue;
            pixel[1] = color.green;
            pixel[2] = color.red;
            if (bytes == 4)
                pixel[3] = argb ? alpha : 255;
        } else if (argb) {
            if (alpha > 2 || pixel[3] <= 2)
                mix_argb(pixel, color, alpha);
        } else
            mix_rgb(pixel, color, alpha);
    }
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

// LVGL A8 mask + solid text color, intersected before deriving row pointers.
static void blend_glyph(DrawBuffer &buffer, const Area &bounds, const Area &clip, const Glyph &glyph, int64_t left, int64_t top, Color color, uint8_t opacity) noexcept {
    if (!glyph.bitmap || !glyph.width || !glyph.height)
        return;

    const int64_t right = left + glyph.width - 1;
    const int64_t bottom = top + glyph.height - 1;

    if (right < clip.x1 || left > clip.x2 || bottom < clip.y1 || top > clip.y2)
        return;

    const int32_t x1 = int32_t(left < clip.x1 ? clip.x1 : left);
    const int32_t y1 = int32_t(top < clip.y1 ? clip.y1 : top);
    const int32_t x2 = int32_t(right > clip.x2 ? clip.x2 : right);
    const int32_t y2 = int32_t(bottom > clip.y2 ? clip.y2 : bottom);
    const uint8_t pixel_bytes = bytes_per_pixel(buffer.format());
    const bool    argb = buffer.format() == ColorFormat::ARGB8888;

    for (int32_t y = y1; y <= y2; ++y) {
        const uint8_t *mask = glyph.bitmap + (y - top) * glyph.pitch + (x1 - left);
        uint8_t       *pixel = buffer.pixel(uint32_t(x1 - bounds.x1), uint32_t(y - bounds.y1));

        for (int32_t x = x1; x <= x2; ++x) {
            const uint8_t alpha = opacity >= 253 ? *mask : uint8_t((uint32_t(*mask) * opacity) >> 8);

            if (alpha >= 253) {
                pixel[0] = color.blue;
                pixel[1] = color.green;
                pixel[2] = color.red;
                if (argb)
                    pixel[3] = alpha;
            } else if (argb) {
                if (alpha > 2 || pixel[3] <= 2)
                    mix_argb(pixel, color, alpha);
            } else if (alpha != 0) {
                mix_rgb(pixel, color, alpha);
            }
            ++mask;
            pixel += pixel_bytes;
        }
    }
}

static bool render_text(DrawBuffer &buffer, const Area &bounds, const DrawTask &task) noexcept {
    const TextDescriptor &d = task.text;
    const char           *text = d.text;
    int64_t               y = task.area.y1;

    while (*text && y <= task.clip.y2) {
        TextLine line;

        if (!text_line(d, text, task.area.width(), line))
            return false;

        int64_t x = task.area.x1;

        if (d.align == TextAlign::Center)
            x += (task.area.width() - line.width) / 2;
        else if (d.align == TextAlign::Right)
            x += task.area.width() - line.width;

        std::size_t offset = 0;

        while (offset < line.length) {
            const uint32_t letter = text_next(text, offset);
            std::size_t    next_offset = offset;
            const uint32_t next = text_next(text, next_offset);
            Glyph          glyph;

            if (!d.font->glyph(letter, next, glyph, true))
                return false;
            // LVGL baseline formula, including negative bearings and descenders.
            const int64_t left = x + glyph.offset_x;
            const int64_t top = y + d.font->line_height() - d.font->base_line() - glyph.height - glyph.offset_y;

            blend_glyph(buffer, bounds, task.clip, glyph, left, top, d.color, d.opacity);
            if (glyph.advance > 0)
                x += int64_t(glyph.advance) + d.letter_space;
        }
        text += line.length;
        y += int64_t(d.font->line_height()) + d.line_space;
    }
    return true;
}

// LVGL no-mask normal image blend. Intersect before deriving source offsets;
// DrawBuffer::pixel applies each buffer's independent row stride.
static void blend_image(DrawBuffer &buffer, const Area &bounds, const DrawTask &task) noexcept {
    const DrawBuffer &source = *task.image.source;
    const bool        source_alpha = source.format() == ColorFormat::ARGB8888;
    const bool        destination_alpha = buffer.format() == ColorFormat::ARGB8888;
    const uint8_t     src_bytes = bytes_per_pixel(source.format());
    const uint8_t     dst_bytes = bytes_per_pixel(buffer.format());
    const uint8_t     opacity = task.image.opacity;

    for (int32_t y = task.clip.y1; y <= task.clip.y2; ++y) {
        const uint8_t *src = source.pixel(uint32_t(task.clip.x1 - task.area.x1), uint32_t(y - task.area.y1));
        uint8_t       *dst = buffer.pixel(uint32_t(task.clip.x1 - bounds.x1), uint32_t(y - bounds.y1));

        for (int32_t x = task.clip.x1; x <= task.clip.x2; ++x) {
            const Color   color { src[0], src[1], src[2] };
            const uint8_t alpha = source_alpha ? (opacity >= 253 ? src[3] : uint8_t((uint32_t(src[3]) * opacity) >> 8)) : (opacity >= 253 ? 255 : opacity);

            if (alpha >= 253) {
                dst[0] = color.blue;
                dst[1] = color.green;
                dst[2] = color.red;
                if (destination_alpha)
                    dst[3] = alpha;
            } else if (destination_alpha) {
                if (alpha > 2 || dst[3] <= 2)
                    mix_argb(dst, color, alpha);
            } else if (alpha != 0) {
                mix_rgb(dst, color, alpha);
            }
            src += src_bytes;
            dst += dst_bytes;
        }
    }
}

static bool render_line(DrawBuffer &buffer, const Area &bounds, const DrawTask &task) noexcept {
    if (task.line.start.x == task.line.end.x || task.line.start.y == task.line.end.y) {
        blend_fill(buffer, bounds, task, task.line.color, task.line.opacity);
        return true;
    }

    return render_skew_line(buffer, bounds, task);
}

// Adapted from lv_draw_line_iterate: temporary single-segment descriptor,
// original order and rasterizer, while the queue owns just one array task.

static bool render_polyline(DrawBuffer &buffer, const Area &bounds, const DrawTask &task) noexcept {
    LineDescriptor line = task.polyline.style;

    for (size_t i = 1; i < task.polyline.count; ++i) {
        line.start = task.polyline.points[i - 1];
        line.end = task.polyline.points[i];
        if (line.start.x == line.end.x && line.start.y == line.end.y)
            continue;

        const Area area = line_area(line);

        if (!area.intersects(task.clip))
            continue;

        const DrawTask segment(area, task.clip, line);

        if (!render_line(buffer, bounds, segment))
            return false;
    }

    return true;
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
                if (task->fill.radius == 0 && task->fill.gradient.direction() == GradientDirection::None) {
                    blend_fill(layer.buffer_, layer.bounds_, *task, task->fill.color, task->fill.opacity);
                } else if (!render_rounded(layer.buffer_, layer.bounds_, *task)) {
                    layer.discard();
                    return false;
                }
                break;

            case DrawTaskType::Border:
                if (!render_rounded(layer.buffer_, layer.bounds_, *task)) {
                    layer.discard();
                    return false;
                }
                break;

            case DrawTaskType::Line:
                if (!render_line(layer.buffer_, layer.bounds_, *task)) {
                    layer.discard();
                    return false;
                }
                break;

            case DrawTaskType::Polyline:
                if (!render_polyline(layer.buffer_, layer.bounds_, *task)) {
                    layer.discard();
                    return false;
                }
                break;

            case DrawTaskType::Image:
                blend_image(layer.buffer_, layer.bounds_, *task);
                break;

            case DrawTaskType::Text:
                if (!render_text(layer.buffer_, layer.bounds_, *task)) {
                    layer.discard();
                    return false;
                }
                break;
        }

        layer.head_ = task->next;
        delete task;
    }

    layer.tail_ = nullptr;
    return true;
}

} // namespace lacon
