// Internal task representation; LVGL provenance and MIT notice: draw.cpp.
#ifndef LACON_DRAW_DRAW_PRIVATE_HPP
#define LACON_DRAW_DRAW_PRIVATE_HPP

#include "draw.hpp"

namespace lacon {

enum class DrawTaskType {
    Fill,
    Border,
    Line,
    Text,
    Image
};

// Descriptor and task share a single allocation, as in lv_draw_add_task.
// Only the descriptor selected by type is active; all are trivially destructible.

struct DrawTask {
    DrawTask    *next = nullptr;
    DrawTaskType type;
    Area         area;
    Area         clip;

    union {
        FillDescriptor   fill;
        BorderDescriptor border;
        LineDescriptor   line;
        TextDescriptor   text;
        ImageDescriptor  image;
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

    DrawTask(Area area, Area clip, const TextDescriptor &descriptor) noexcept
        : type(DrawTaskType::Text), area(area), clip(clip), text(descriptor) {
    }

    DrawTask(Area area, Area clip, const ImageDescriptor &descriptor) noexcept
        : type(DrawTaskType::Image), area(area), clip(clip), image(descriptor) {
    }
};

// Shared mask blending uses the same destination-format rounding as A8 glyphs.

void blend_mask_row(DrawBuffer &buffer, const Area &bounds, int32_t x, int32_t y, const uint8_t *mask, int32_t length, Color color) noexcept;
void blend_gradient_row(DrawBuffer &buffer, const Area &bounds, int32_t x, int32_t y, const uint8_t *mask, int32_t length, const Color32 *colors) noexcept;
bool render_rounded(DrawBuffer &buffer, const Area &bounds, const DrawTask &task) noexcept;

// Exact axis-aligned raster bounds from lv_draw_sw_line.c. Caller validates
// endpoints and positive width <= coord_max, so intermediate sums fit int32_t.

Area line_area(const LineDescriptor &descriptor) noexcept;

} // namespace lacon
#endif // LACON_DRAW_DRAW_PRIVATE_HPP
