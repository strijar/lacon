// Internal task representation; LVGL provenance and MIT notice: draw.cpp.
#ifndef LACON_DRAW_DRAW_PRIVATE_HPP
#define LACON_DRAW_DRAW_PRIVATE_HPP

#include "draw.hpp"

namespace lacon {

enum class DrawTaskType {
    Fill,
    Border,
    Line,
    Polyline,
    Text,
    Image
};

struct PolylineDescriptor {
    Point         *points;
    size_t         count;
    LineDescriptor style;
};

// Descriptor and task share a single allocation, as in lv_draw_add_task.
// Only the descriptor selected by type is active; all are trivially destructible.

struct DrawTask {
    DrawTask    *next = nullptr;
    DrawTaskType type;
    Area         area;
    Area         clip;

    union {
        FillDescriptor     fill;
        BorderDescriptor   border;
        LineDescriptor     line;
        PolylineDescriptor polyline;
        TextDescriptor     text;
        ImageDescriptor    image;
    };

    DrawTask(Area area, Area clip, const FillDescriptor &descriptor) noexcept
        : type(DrawTaskType::Fill), area(area), clip(clip), fill(descriptor) {
    }

    DrawTask(Area area, Area clip, const BorderDescriptor &descriptor) noexcept
        : type(DrawTaskType::Border), area(area), clip(clip), border(descriptor) {
    }

    DrawTask(Area area, Area clip, const LineDescriptor &descriptor) noexcept
        : type(DrawTaskType::Line), area(area), clip(clip), line(descriptor) {
    }

    DrawTask(Area area, Area clip, const PolylineDescriptor &descriptor) noexcept
        : type(DrawTaskType::Polyline), area(area), clip(clip), polyline(descriptor) {
    }

    ~DrawTask() noexcept {
        if (type == DrawTaskType::Polyline)
            delete[] polyline.points;
    }

    DrawTask(Area area, Area clip, const TextDescriptor &descriptor) noexcept
        : type(DrawTaskType::Text), area(area), clip(clip), text(descriptor) {
    }

    DrawTask(Area area, Area clip, const ImageDescriptor &descriptor) noexcept
        : type(DrawTaskType::Image), area(area), clip(clip), image(descriptor) {
    }
};

// Implemented by exactly one compile-time-selected blend backend.
void blend_fill(DrawBuffer &buffer, const Area &bounds, const DrawTask &task, Color color, uint8_t opacity) noexcept;
void blend_glyph(DrawBuffer &buffer, const Area &bounds, const Area &clip, const Glyph &glyph, int64_t left, int64_t top, Color color, uint8_t opacity) noexcept;
void blend_image(DrawBuffer &buffer, const Area &bounds, const DrawTask &task) noexcept;

// Shared mask blending uses the same destination-format rounding as A8 glyphs.

void blend_mask_row(DrawBuffer &buffer, const Area &bounds, int32_t x, int32_t y, const uint8_t *mask, int32_t length, Color color) noexcept;
void blend_gradient_row(DrawBuffer &buffer, const Area &bounds, int32_t x, int32_t y, const uint8_t *mask, int32_t length, const Color32 *colors) noexcept;
bool render_rounded(DrawBuffer &buffer, const Area &bounds, const DrawTask &task) noexcept;

// LVGL four-edge AA mask renderer for diagonals; one raster-width row allocation.

int32_t skew_line_width(const LineDescriptor &descriptor) noexcept;
bool    render_skew_line(DrawBuffer &buffer, const Area &bounds, const DrawTask &task) noexcept;

// Exact axial bounds and conservative diagonal bounds from lv_draw_sw_line.c.
// Caller validates endpoints/width and the diagonal span domain first.

Area line_area(const LineDescriptor &descriptor) noexcept;

} // namespace lacon
#endif // LACON_DRAW_DRAW_PRIVATE_HPP
