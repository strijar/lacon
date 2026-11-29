/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2022-2024 Belousov Oleg aka R1CBU
 * Adapted from TRX-Brass Firmware/brass_gui/src/widgets/lv_spectrum.c.
 * Preserves nearest-bin sampling, peak hold/decay per update, peak scrolling
 * and vertical-line fill. Modified for native Object, explicit timestamps,
 * transactional storage, bounded coordinates and LVGL-style polyline tasks.
 * See extra/COPYING.LGPL-2.1.
 */
#include "spectrum.hpp"
#include "core/math.hpp"
#include <cmath>
#include <new>

namespace lacon {

Spectrum::Spectrum(Object *parent) noexcept
    : Object(parent) {
    set_clickable(false);
}

Spectrum::~Spectrum() noexcept {
    delete[] samples_;
    delete[] points_;
}

bool Spectrum::set_data_size(size_t count) noexcept {
    if (count == 1 || count > 65535)
        return false;

    if (count == count_)
        return true;

    Sample *samples = count ? new (std::nothrow) Sample[count] : nullptr;
    Point  *points = count ? new (std::nothrow) Point[count + 1] : nullptr;

    if (count && (!samples || !points)) {
        delete[] samples;
        delete[] points;
        return false;
    }

    delete[] samples_;
    delete[] points_;
    samples_ = samples;
    points_ = points;
    count_ = count;
    clear_data(0);
    return true;
}

void Spectrum::clear_data(uint32_t now_ms) noexcept {
    for (size_t i = 0; i < count_; ++i)
        samples_[i] = { float(minimum_), float(minimum_), now_ms };

    remainder_ = 0;
    invalidate();
}

bool Spectrum::sample(size_t index, float &value, float &peak_value) const noexcept {
    if (index >= count_)
        return false;

    value = samples_[index].value;
    peak_value = samples_[index].peak;
    return true;
}

bool Spectrum::add_data(const float *data, size_t count, uint32_t now_ms) noexcept {
    if (!data || !count || !count_ || count > SIZE_MAX / count_)
        return false;

    for (size_t i = 0; i < count_; ++i) {
        if (!std::isfinite(data[i * count / count_]))
            return false;
    }

    for (size_t i = 0; i < count_; ++i) {
        Sample &s = samples_[i];

        s.value = data[i * count / count_];

        if (!peak_on_)
            continue;

        if (s.value > s.peak) {
            s.peak = s.value;
            s.time = now_ms;
        } else if (uint32_t(now_ms - s.time) > peak_hold_) {
            // Brass decays once per update. Keep finite even for extreme inputs.
            const double decayed = double(s.peak) - peak_speed_;

            s.peak = float(decayed < minimum_ ? minimum_ : decayed);
        }
    }

    invalidate();
    return true;
}

bool Spectrum::set_range(int16_t minimum, int16_t maximum) noexcept {
    if (minimum >= maximum)
        return false;

    minimum_ = minimum;
    maximum_ = maximum;
    invalidate();

    return true;
}

bool Spectrum::set_span(int32_t hz) noexcept {
    if (hz <= 0)
        return false;

    span_ = hz;
    remainder_ = 0;
    return true;
}

void Spectrum::scroll_data(int32_t delta_hz, uint32_t now_ms) noexcept {
    if (!count_)
        return;

    const int64_t bin = span_ / int64_t(count_);

    if (!bin)
        return;

    const int64_t total = remainder_ + delta_hz;
    const int64_t shift = total / bin;

    remainder_ = total % bin;

    if (!shift)
        return;

    // Copy in the direction that does not overwrite unread peak history.

    for (size_t step = 0; step < count_; ++step) {
        const size_t  i = shift > 0 ? step : count_ - 1 - step;
        const int64_t source = int64_t(i) + shift;

        if (source < 0 || source >= int64_t(count_)) {
            samples_[i].peak = minimum_;
            samples_[i].time = now_ms;
        } else {
            samples_[i].peak = samples_[source].peak;
            samples_[i].time = samples_[source].time;
        }
    }

    invalidate();
}

void Spectrum::set_filled(bool enabled) noexcept {
    filled_ = enabled;
    invalidate();
}

void Spectrum::set_peak(bool enabled) noexcept {
    peak_on_ = enabled;
    invalidate();
}

bool Spectrum::set_peak_speed(float db_per_update) noexcept {
    if (!std::isfinite(db_per_update) || db_per_update < 0)
        return false;

    peak_speed_ = db_per_update;
    return true;
}

LineDescriptor Spectrum::line_style(Part part) const noexcept {
    LineDescriptor line;
    const uint8_t  opacity = draw_opacity();

    line.color = style_value(StyleProperty::LineColor, part).color;
    line.width = style_value(StyleProperty::LineWidth, part).number;
    line.opacity = uint8_t(clamp(style_value(StyleProperty::LineOpacity, part).number, 0, 255));

    if (opacity < 253)
        line.opacity = uint8_t(uint32_t(line.opacity) * opacity >> 8);

    return line;
}

Point Spectrum::point(size_t index, float value, const Area &bounds) const noexcept {
    // Inclusive Lacon/LVGL geometry; clamp before converting to integer pixels.

    const double level = value < minimum_ ? minimum_ : value > maximum_ ? maximum_
                                                                        : double(value);
    const double fraction = (level - minimum_) / (int32_t(maximum_) - minimum_);

    return { bounds.x1 + int32_t(index * uint64_t(bounds.width()) / count_),
             bounds.y2 - int32_t(fraction * (bounds.height() - 1)) };
}

bool Spectrum::on_draw(Layer &layer) const noexcept {
    if (!Object::on_draw(layer))
        return false;

    if (!count_ || area().empty())
        return true;

    const int32_t left = content_space(BorderSide::Left);
    const int32_t right = content_space(BorderSide::Right);
    const int32_t top = content_space(BorderSide::Top);
    const int32_t bottom = content_space(BorderSide::Bottom);

    if (left < 0 || right < 0 || top < 0 || bottom < 0)
        return false;

    if (int64_t(left) + right >= width() || int64_t(top) + bottom >= height())
        return true;

    const Area bounds { area().x1 + left, area().y1 + top, area().x2 - right, area().y2 - bottom };
    const Area saved = layer.clip();
    Area       clip;

    if (!bounds.intersect(saved, clip))
        return true;

    if (!layer.set_clip(clip))
        return false;

    bool ok = true;

    // Peaks underneath the entire signal; each contour is one copied task.

    if (peak_on_) {
        points_[0] = { bounds.x1, bounds.y2 };

        for (size_t i = 0; i < count_; ++i)
            points_[i + 1] = point(i, samples_[i].peak, bounds);

        ok = layer.polyline(points_, count_ + 1, line_style(PeakPart));
    }

    if (ok) {
        LineDescriptor line = line_style(Part::Indicator);

        if (filled_) {
            for (size_t i = 0; i < count_ && ok; ++i) {
                line.start = point(i, samples_[i].value, bounds);
                // Axial rasterization excludes the greater endpoint.
                line.end = { line.start.x, bounds.y2 + 1 };
                ok = layer.line(line);
            }
        } else {
            points_[0] = { bounds.x1, bounds.y2 };

            for (size_t i = 0; i < count_; ++i)
                points_[i + 1] = point(i, samples_[i].value, bounds);

            ok = layer.polyline(points_, count_ + 1, line);
        }
    }

    layer.set_clip(saved);
    return ok;
}

} // namespace lacon
