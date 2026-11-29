/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2022-2025 Belousov Oleg aka R1CBU
 * Adapted from TRX-Brass Firmware/brass_gui/src/widgets/lv_waterfall.c.
 * Retains duplicate-row ring, palette interpolation, fractional horizontal
 * scrolling and one-row retune gate. Replaces the child Image/cache with
 * native DrawBuffer ownership and clipped Layer::image; validates input,
 * initialization, allocation and integer bounds. See extra/COPYING.LGPL-2.1.
 */
#include "waterfall.hpp"
#include "draw/draw.hpp"
#include "core/math.hpp"
#include <cmath>
#include <cstring>

namespace lacon {

Waterfall::Waterfall(Object *parent) noexcept
    : Object(parent) {
    set_clickable(false);

    for (unsigned i = 0; i < 256; ++i)
        palette_[i] = Color::rgb(uint8_t(i), uint8_t(i), uint8_t(i));
}

bool Waterfall::set_data_size(uint32_t width, uint32_t rows) noexcept {
    if (!width && !rows) {
        buffer_.reset();
    } else {
        if (!width || !rows || width > 65535 || rows > 32767)
            return false;

        if (!buffer_.allocate(width, rows * 2, ColorFormat::XRGB8888))
            return false;
    }

    rows_ = rows;
    head_ = 0;
    clear_data();

    return true;
}

bool Waterfall::set_gradient(const Gradient &gradient) noexcept {
    if (!gradient.stop_count())
        return false;

    uint8_t stop = 0;

    for (unsigned i = 0; i < 256; ++i) {
        if (i <= gradient.stop(0).position) {
            palette_[i] = gradient.stop(0).color;
            continue;
        }

        while (stop + 1 < gradient.stop_count() && i > gradient.stop(stop + 1).position)
            ++stop;

        const GradientStop from = gradient.stop(stop);

        if (stop + 1 == gradient.stop_count()) {
            palette_[i] = from.color;
        } else {
            const GradientStop to = gradient.stop(stop + 1);
            const unsigned     range = to.position - from.position;
            const uint8_t      weight = range ? uint8_t((i - from.position) * 255 / range) : 255;

            palette_[i] = mix(to.color, from.color, weight);
        }
    }

    return true;
}

bool Waterfall::set_range(int16_t minimum, int16_t maximum) noexcept {
    if (minimum >= maximum)
        return false;

    minimum_ = minimum;
    maximum_ = maximum;

    return true;
}

bool Waterfall::set_span(int32_t hz) noexcept {
    if (hz <= 0)
        return false;

    span_ = hz;
    scroll_numerator_ = 0;
    return true;
}

void Waterfall::clear_data() noexcept {
    buffer_.clear();
    scroll_numerator_ = 0;
    skip_next_line_ = false;
    invalidate();
}

int32_t Waterfall::scroll_data(int32_t delta_hz) noexcept {
    if (buffer_.empty())
        return 0;

    const int64_t width = buffer_.width();

    scroll_numerator_ += int64_t(delta_hz) * width;

    const int64_t pixels = scroll_numerator_ / span_;

    scroll_numerator_ -= pixels * span_;
    skip_next_line_ = true;

    if (!pixels)
        return 0;

    if (pixels > width || pixels < -width) {
        clear_data();
        return 0;
    }

    const size_t offset = size_t(pixels < 0 ? -pixels : pixels) * 4;
    const size_t tail = size_t(width) * 4 - offset;
    const size_t stride = buffer_.stride();

    for (uint32_t y = 0; y < rows_; ++y) {
        uint8_t *row = buffer_.pixel(0, y);

        if (pixels > 0) {
            std::memmove(row, row + offset, tail);
            std::memset(row + tail, 0, offset);
        } else {
            std::memmove(row + offset, row, tail);
            std::memset(row, 0, offset);
        }
        std::memcpy(row + rows_ * stride, row, stride);
    }

    invalidate();
    return int32_t(pixels * span_ / width);
}

bool Waterfall::add_data(const float *data, size_t count) noexcept {
    if (!data || !count || buffer_.empty() || count > SIZE_MAX / buffer_.width())
        return false;

    for (uint32_t x = 0; x < buffer_.width(); ++x) {
        if (!std::isfinite(data[size_t(x) * count / buffer_.width()]))
            return false;
    }

    if (skip_next_line_) {
        skip_next_line_ = false;
        return true;
    }

    head_ = head_ ? head_ - 1 : rows_ - 1;

    uint8_t *row = buffer_.pixel(0, head_);

    for (uint32_t x = 0; x < buffer_.width(); ++x) {
        const double   value = data[size_t(x) * count / buffer_.width()];
        const double   level = value < minimum_ ? 0 : value > maximum_ ? 1
                                                                       : (value - minimum_) / (int32_t(maximum_) - minimum_);
        const uint32_t pixel = palette_[uint8_t(level * 255)].to_xrgb8888();

        std::memcpy(row + size_t(x) * 4, &pixel, sizeof(pixel));
    }

    std::memcpy(row + rows_ * buffer_.stride(), row, buffer_.stride());
    invalidate();
    return true;
}

bool Waterfall::on_draw(Layer &layer) const noexcept {
    if (!Object::on_draw(layer))
        return false;

    if (buffer_.empty() || area().empty())
        return true;

    const int32_t left = content_space(BorderSide::Left);
    const int32_t right = content_space(BorderSide::Right);
    const int32_t top = content_space(BorderSide::Top);
    const int32_t bottom = content_space(BorderSide::Bottom);

    if (left < 0 || right < 0 || top < 0 || bottom < 0)
        return false;

    if (int64_t(left) + right >= width() || int64_t(top) + bottom >= height())
        return true;

    const Area    content { area().x1 + left, area().y1 + top, area().x2 - right, area().y2 - bottom };
    const int64_t x = int64_t(content.x1) + (int64_t(content.width()) - buffer_.width()) / 2;
    const int64_t y = int64_t(content.y1) - head_;
    const Area    saved = layer.clip();
    Area          clip;
    Area          visible = content;

    visible.y2 = content.y1 + int32_t(rows_ < uint32_t(content.height()) ? rows_ : content.height()) - 1;

    if (!visible.intersect(saved, clip))
        return true;

    if (x < coord_min || x > coord_max || y < coord_min || y > coord_max)
        return false;

    ImageDescriptor image;
    const uint8_t   opacity = draw_opacity();

    image.source = &buffer_;
    image.opacity = uint8_t(clamp(style_value(StyleProperty::ImageOpacity).number, 0, 255));

    if (opacity < 253)
        image.opacity = uint8_t(uint32_t(image.opacity) * opacity >> 8);

    if (!layer.set_clip(clip))
        return false;

    const bool ok = layer.image({ int32_t(x), int32_t(y) }, image);

    layer.set_clip(saved);
    return ok;
}

} // namespace lacon
