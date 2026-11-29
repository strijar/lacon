/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/draw/lv_draw.h, lv_draw.c, lv_draw_rect.c, lv_draw_line.c;
 * src/draw/lv_draw_image.c (native-size image task);
 * src/draw/sw/lv_draw_sw_line.c (line bounds). */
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
#include "draw_gradient_private.hpp"
#include "draw_label_private.hpp"
#include "core/math.hpp"

#include <new>
#include <cstring>

namespace lacon {

static bool valid_point(Point point) noexcept {
    return point.x >= coord_min && point.x <= coord_max && point.y >= coord_min && point.y <= coord_max;
}

static bool valid_area(const Area &area) noexcept {
    return valid_point({ area.x1, area.y1 }) && valid_point({ area.x2, area.y2 });
}

Layer::Layer(DrawBuffer &buffer, Point origin) noexcept
    : buffer_(buffer) {
    if (buffer.empty() || !valid_point(origin))
        return;

    if (buffer.format() != ColorFormat::RGB888 && buffer.format() != ColorFormat::XRGB8888 && buffer.format() != ColorFormat::ARGB8888)
        return;

    const int64_t right = int64_t(origin.x) + buffer.width() - 1;
    const int64_t bottom = int64_t(origin.y) + buffer.height() - 1;

    if (right > coord_max || bottom > coord_max)
        return;

    bounds_ = { origin.x, origin.y, int32_t(right), int32_t(bottom) };
    clip_ = bounds_;
}

Layer::~Layer() noexcept {
    discard();
}

bool Layer::set_clip(const Area &area) noexcept {
    if (!valid() || !valid_area(area))
        return false;

    bounds_.intersect(area, clip_);
    return true;
}

void Layer::append(DrawTask *task) noexcept {
    if (tail_)
        tail_->next = task;
    else
        head_ = task;

    tail_ = task;
}

bool Layer::fill(const Area &area, const FillDescriptor &descriptor) noexcept {
    if (!valid() || !valid_area(area) || descriptor.radius < 0 || descriptor.radius > coord_max)
        return false;

    GradientState gradient;

    if (!gradient.init(descriptor.gradient, area.size()))
        return false;

    if (descriptor.opacity <= 2 || !area.intersects(clip_))
        return true;

    auto *task = new (std::nothrow) DrawTask(area, clip_, descriptor);

    if (!task)
        return false;

    append(task);
    return true;
}

bool Layer::border(const Area &area, const BorderDescriptor &descriptor) noexcept {
    if (!valid() || !valid_area(area) || descriptor.width < 0 || descriptor.width > coord_max ||
        descriptor.radius < 0 || descriptor.radius > coord_max || (unsigned(descriptor.sides) & ~15U))
        return false;
    if (!descriptor.width || descriptor.sides == BorderSide::None || descriptor.opacity <= 2 || !area.intersects(clip_))
        return true;
    auto *task = new (std::nothrow) DrawTask(area, clip_, descriptor);
    if (!task)
        return false;
    append(task);
    return true;
}

Area line_area(const LineDescriptor &descriptor) noexcept {
    const int32_t width = descriptor.width - 1;
    const int32_t half0 = width >> 1;
    const int32_t half1 = half0 + (width & 1);

    if (descriptor.start.y == descriptor.end.y) {
        return { min(descriptor.start.x, descriptor.end.x), descriptor.start.y - half1, max(descriptor.start.x, descriptor.end.x) - 1, descriptor.start.y + half0 };
    }

    if (descriptor.start.x != descriptor.end.x) {
        const int32_t margin = skew_line_width(descriptor);

        return { min(descriptor.start.x, descriptor.end.x) - margin,
                 min(descriptor.start.y, descriptor.end.y) - margin,
                 max(descriptor.start.x, descriptor.end.x) + margin,
                 max(descriptor.start.y, descriptor.end.y) + margin };
    }

    return { descriptor.start.x - half1, min(descriptor.start.y, descriptor.end.y), descriptor.start.x + half0, max(descriptor.start.y, descriptor.end.y) - 1 };
}

static bool checked_line_area(const LineDescriptor &descriptor, Area &area) noexcept {
    area = {};

    if (!valid_point(descriptor.start) || !valid_point(descriptor.end) ||
        descriptor.width < 0 || descriptor.width > coord_max)
        return false;

    if (descriptor.start.x != descriptor.end.x && descriptor.start.y != descriptor.end.y) {
        const int64_t dx = int64_t(descriptor.end.x) - descriptor.start.x;
        const int64_t dy = int64_t(descriptor.end.y) - descriptor.start.y;

        // Bound the LVGL fixed-point mask domain; absolute placement is unrestricted.
        if (dx < -65535 || dx > 65535 || dy < -65535 || dy > 65535 || descriptor.width > 32767)
            return false;
    }

    if (descriptor.width == 0 || descriptor.opacity <= 2 ||
        (descriptor.start.x == descriptor.end.x && descriptor.start.y == descriptor.end.y))
        return true;

    area = line_area(descriptor);
    return valid_area(area);
}

bool Layer::line(const LineDescriptor &descriptor) noexcept {
    Area area;

    if (!valid() || !checked_line_area(descriptor, area))
        return false;

    if (!area.intersects(clip_))
        return true;

    auto *task = new (std::nothrow) DrawTask(area, clip_, descriptor);

    if (!task)
        return false;

    append(task);
    return true;
}

bool Layer::polyline(const Point *points, size_t count, const LineDescriptor &descriptor) noexcept {
    if (!valid() || (!points && count) || count > SIZE_MAX / sizeof(Point) ||
        descriptor.width < 0 || descriptor.width > coord_max)
        return false;

    Area           area;
    LineDescriptor segment = descriptor;

    if (count && !valid_point(points[0]))
        return false;

    // Validate every segment before allocating or appending anything.
    for (size_t i = 1; i < count; ++i) {
        Area part;

        segment.start = points[i - 1];
        segment.end = points[i];
        if (!checked_line_area(segment, part))
            return false;

        area = area.joined(part);
    }

    if (!area.intersects(clip_))
        return true;

    Point *copy = new (std::nothrow) Point[count];

    if (!copy)
        return false;

    std::memcpy(copy, points, count * sizeof(Point));

    auto *task = new (std::nothrow) DrawTask(area, clip_, PolylineDescriptor { copy, count, descriptor });

    if (!task) {
        delete[] copy;
        return false;
    }

    append(task);
    return true;
}

bool Layer::text(const Area &area, const TextDescriptor &descriptor) noexcept {
    if (!valid() || !valid_area(area) || !text_descriptor_valid(descriptor))
        return false;

    Area clip;

    if (descriptor.opacity <= 2 || !*descriptor.text || !area.intersect(clip_, clip))
        return true;
    auto *task = new (std::nothrow) DrawTask(area, clip, descriptor);
    if (!task)
        return false;
    append(task);
    return true;
}

bool Layer::image(Point origin, const ImageDescriptor &descriptor) noexcept {
    const DrawBuffer *source = descriptor.source;

    if (!valid() || !valid_point(origin) || !source || source->empty())
        return false;

    if (source->format() != ColorFormat::RGB888 && source->format() != ColorFormat::XRGB8888 && source->format() != ColorFormat::ARGB8888)
        return false;

    const uintptr_t src = reinterpret_cast<uintptr_t>(source->data());
    const uintptr_t dst = reinterpret_cast<uintptr_t>(buffer_.data());

    if (src <= dst ? dst - src < source->capacity() : src - dst < buffer_.capacity())
        return false;

    const int64_t right = int64_t(origin.x) + source->width() - 1;
    const int64_t bottom = int64_t(origin.y) + source->height() - 1;

    if (right > coord_max || bottom > coord_max)
        return false;

    const Area area { origin.x, origin.y, int32_t(right), int32_t(bottom) };
    Area       clip;

    if (descriptor.opacity <= 2 || !area.intersect(clip_, clip))
        return true;

    auto *task = new (std::nothrow) DrawTask(area, clip, descriptor);

    if (!task)
        return false;
    append(task);
    return true;
}

void Layer::discard() noexcept {
    while (head_) {
        DrawTask *next = head_->next;

        delete head_;
        head_ = next;
    }

    tail_ = nullptr;
}

} // namespace lacon
