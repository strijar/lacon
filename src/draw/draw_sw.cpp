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

// LVGL lv_draw_unit_draw_letter rejects an off-clip glyph before bitmap access.
// Bitmap fonts provide exact boxes in metrics; FreeType needs rasterization.
static bool glyph_outside(const Glyph &glyph, int64_t x, int64_t baseline, const Area &clip) noexcept {
    if (!glyph.width || !glyph.height)
        return false; // Empty or unknown box: preserve the existing fallback.

    const int64_t left = x + glyph.offset_x;
    const int64_t top = baseline - glyph.height - glyph.offset_y;

    return left > clip.x2 || left + glyph.width - 1 < clip.x1 ||
           top > clip.y2 || top + glyph.height - 1 < clip.y1;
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

            if (!d.font->glyph(letter, next, glyph))
                return false;

            const int64_t baseline = y + d.font->line_height() - d.font->base_line();

            if (!glyph_outside(glyph, x, baseline, task.clip)) {
                if (!d.font->glyph(letter, next, glyph, true))
                    return false;

                // LVGL baseline formula, including negative bearings and descenders.
                const int64_t left = x + glyph.offset_x;
                const int64_t top = baseline - glyph.height - glyph.offset_y;

                blend_glyph(buffer, bounds, task.clip, glyph, left, top, d.color, d.opacity);
            }

            if (glyph.advance > 0)
                x += int64_t(glyph.advance) + d.letter_space;
        }
        text += line.length;
        y += int64_t(d.font->line_height()) + d.line_space;
    }
    return true;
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
