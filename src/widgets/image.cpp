/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/widgets/image/lv_image.c (borrowed RAM source, center alignment, clipping),
 * src/core/lv_obj_draw.c (image opacity). No decoders or transforms. */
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

#include "image.hpp"
#include "draw/draw.hpp"
#include "core/math.hpp"

namespace lacon {

Image::Image(Object *parent) noexcept
    : Object(parent) {
    set_clickable(false);
}

bool Image::set_source(const DrawBuffer *source) noexcept {
    if (source && (source->empty() || (source->format() != ColorFormat::RGB888 &&
                                       source->format() != ColorFormat::XRGB8888 && source->format() != ColorFormat::ARGB8888)))
        return false;

    source_ = source;
    invalidate();
    return true;
}

// LVGL image self-size is the source's native dimensions, before padding.
bool Image::measure_content(int32_t, Size &result) const noexcept {
    if (!source_) {
        result = {};
        return true;
    }
    if (source_->width() > uint32_t(coord_max) || source_->height() > uint32_t(coord_max))
        return false;
    result = { int32_t(source_->width()), int32_t(source_->height()) };
    return true;
}

bool Image::on_draw(Layer &layer) const noexcept {
    if (!Object::on_draw(layer))
        return false;

    if (!source_ || area().empty())
        return true;

    const Area    bounds = area();

    const int64_t x = int64_t(bounds.x1) + int64_t(width() / 2) - source_->width() / 2;
    const int64_t y = int64_t(bounds.y1) + int64_t(height() / 2) - source_->height() / 2;

    if (x < coord_min || x > coord_max || y < coord_min || y > coord_max)
        return false;

    ImageDescriptor descriptor;
    const uint8_t   opacity = draw_opacity();
    const Area      previous_clip = layer.clip();
    Area            clip;

    descriptor.source = source_;
    descriptor.opacity = uint8_t(clamp(style_value(StyleProperty::ImageOpacity).number, 0, 255));

    if (opacity < 253)
        descriptor.opacity = uint8_t((uint32_t(descriptor.opacity) * opacity) >> 8);

    if (!bounds.intersect(previous_clip, clip))
        return true;

    if (!layer.set_clip(clip))
        return false;

    const bool ok = layer.image({ int32_t(x), int32_t(y) }, descriptor);

    layer.set_clip(previous_clip);
    return ok;
}

} // namespace lacon
