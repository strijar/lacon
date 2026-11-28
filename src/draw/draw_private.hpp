// Internal task representation; LVGL provenance and MIT notice: draw.cpp.
#ifndef LACON_DRAW_DRAW_PRIVATE_HPP
#define LACON_DRAW_DRAW_PRIVATE_HPP

#include "draw.hpp"

namespace lacon {

enum class DrawTaskType {
    Fill,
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
        FillDescriptor  fill;
        LineDescriptor  line;
        TextDescriptor  text;
        ImageDescriptor image;
    };

    DrawTask(Area area, Area clip, const FillDescriptor &descriptor) noexcept
        : type(DrawTaskType::Fill), area(area), clip(clip), fill(descriptor) {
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

// Exact axis-aligned raster bounds from lv_draw_sw_line.c. Caller validates
// endpoints and positive width <= coord_max, so intermediate sums fit int32_t.
Area line_area(const LineDescriptor &descriptor) noexcept;

} // namespace lacon
#endif // LACON_DRAW_DRAW_PRIVATE_HPP
