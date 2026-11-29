/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2022-2024 Belousov Oleg aka R1CBU
 * Adapted from TRX-Brass Firmware/brass_gui/src/widgets/lv_spectrum.h/.c.
 * Native Lacon adaptation: owned buffers, checked input and batched drawing.
 * See extra/COPYING.LGPL-2.1.
 */
#ifndef LACON_EXTRA_SPECTRUM_HPP
#define LACON_EXTRA_SPECTRUM_HPP

#include "core/object.hpp"
#include "draw/draw.hpp"
#include <stddef.h>

namespace lacon {

// Application widget, no FFT or timers. Use on the GUI thread between refreshes.
// Child ownership is the ordinary Object contract: children must be heap allocated.
// Indicator styles the signal; PeakPart styles peaks (LineColor/Width/Opacity).
// Main supplies background/border/padding. Drawing is clipped to the content area.

class Spectrum : public Object {
  public:
    static constexpr Part PeakPart = Part::CustomFirst;

    explicit Spectrum(Object *parent = nullptr) noexcept;
    ~Spectrum() noexcept override;

    // 0 releases storage; otherwise 2..65535. Transactional allocation of samples
    // and drawing scratch. Changing size resets data/peaks to minimum; same size
    // preserves data. False leaves the previous state intact.

    bool   set_data_size(size_t count) noexcept;
    size_t data_size() const noexcept {
        return count_;
    }

    // Copies input using Brass index i * input_count / data_size (no averaging).
    // Rejects empty/null input, absent storage or nonfinite selected samples.
    // now_ms is a caller-supplied monotonic uint32_t millisecond clock; wrap works
    // provided intervals are below 2^31 ms. Invalidate is automatic.

    bool add_data(const float *data, size_t count, uint32_t now_ms) noexcept;
    void clear_data(uint32_t now_ms) noexcept; // Clears BOTH signal and peaks.
    bool sample(size_t index, float &value, float &peak) const noexcept;

    bool    set_range(int16_t minimum, int16_t maximum) noexcept;
    int16_t minimum() const noexcept {
        return minimum_;
    }

    int16_t maximum() const noexcept {
        return maximum_;
    }

    bool    set_span(int32_t hz) noexcept; // Positive; resets accumulated scroll remainder.
    int32_t span() const noexcept {
        return span_;
    }

    // Shifts only peak history, as in Brass. Positive Hz moves it to the left.
    // Integer Hz/bin = span/data_size; zero means no shift. Sub-bin remainder
    // accumulates; newly exposed bins reset to minimum. No out-of-range reads.

    void scroll_data(int32_t delta_hz, uint32_t now_ms) noexcept;

    void set_filled(bool enabled) noexcept;
    bool filled() const noexcept {
        return filled_;
    }

    void set_peak(bool enabled) noexcept;
    bool peak() const noexcept {
        return peak_on_;
    }

    void set_peak_hold(uint16_t ms) noexcept {
        peak_hold_ = ms;
    }

    uint16_t peak_hold() const noexcept {
        return peak_hold_;
    }

    bool  set_peak_speed(float db_per_update) noexcept; // Finite, >=0; not dB/second.
    float peak_speed() const noexcept {
        return peak_speed_;
    }

    bool on_draw(Layer &layer) const noexcept override;

  private:
    struct Sample {
        float    value;
        float    peak;
        uint32_t time;
    };

    LineDescriptor line_style(Part part) const noexcept;
    Point          point(size_t index, float value, const Area &bounds) const noexcept;

    Sample  *samples_ = nullptr;
    Point   *points_ = nullptr;
    size_t   count_ = 0;
    int16_t  minimum_ = -40;
    int16_t  maximum_ = 0;
    int32_t  span_ = 100000;
    int64_t  remainder_ = 0;
    uint16_t peak_hold_ = 1000;
    float    peak_speed_ = 0.1f;
    bool     filled_ = false;
    bool     peak_on_ = false;
};

} // namespace lacon
#endif
