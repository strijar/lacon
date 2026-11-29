/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2022-2025 Belousov Oleg aka R1CBU
 * Adapted from TRX-Brass Firmware/brass_gui/src/widgets/lv_waterfall.c/.h.
 * Native ownership, checked inputs and direct Layer image rendering.
 * See extra/COPYING.LGPL-2.1.
 */
#ifndef LACON_EXTRA_WATERFALL_HPP
#define LACON_EXTRA_WATERFALL_HPP

#include "core/object.hpp"
#include "core/gradient.hpp"
#include "draw/draw_buffer.hpp"

namespace lacon {

// GUI thread only, between refreshes. Pixels are borrowed by pending draw tasks:
// do not modify/resize/destroy the widget until those tasks are rendered/discarded.
// Native-size image, top/center aligned in Main content bounds, no scaling.
// Ordinary Object ownership: children must be dynamically allocated.

class Waterfall : public Object {
  public:
    explicit Waterfall(Object *parent = nullptr) noexcept;

    // Width 1..65535, rows 1..32767; (0,0) releases storage. Always clears on
    // success, even for the same size. Allocation failure preserves old history.
    // Explicit dimensions are independent of object layout. Stores 2*rows rows.

    bool     set_data_size(uint32_t width, uint32_t rows) noexcept;
    uint32_t data_size() const noexcept {
        return buffer_.width();
    }

    uint32_t history_rows() const noexcept {
        return rows_;
    }

    // Build a copied 256-color palette from ordered Gradient stops (opacity and
    // geometry ignored, as in Brass). Empty gradient fails without changes.
    // Only future rows change color. Default palette is black-to-white.

    bool    set_gradient(const Gradient &gradient) noexcept;
    bool    set_range(int16_t minimum, int16_t maximum) noexcept;

    int16_t minimum() const noexcept {
        return minimum_;
    }

    int16_t maximum() const noexcept {
        return maximum_;
    }

    bool    set_span(int32_t hz) noexcept; // Positive; resets fractional remainder.
    int32_t span() const noexcept {
        return span_;
    }

    // Nearest-bin sampling x*count/data_size. Selected values must be finite.
    // Input is copied; false leaves history and the skip gate unchanged.
    // True also means intentional discard of the first valid row after retune.

    bool add_data(const float *data, size_t count) noexcept;
    void clear_data() noexcept; // Black, not palette[0]; keeps head, resets scroll/gate.

    // Positive Hz shifts history left; uses storage width (one bin = one pixel).
    // Exact fractional remainder. Returns applied whole-pixel shift in Hz.
    // Every call with storage gates the next valid row, including subpixel shifts.
    // Shifts beyond full width clear history and return zero, as in Brass.

    int32_t scroll_data(int32_t delta_hz) noexcept;

    bool on_draw(Layer &layer) const noexcept override;

  private:
    DrawBuffer buffer_;
    Color      palette_[256];
    uint32_t   rows_ = 0;
    uint32_t   head_ = 0;
    int16_t    minimum_ = -40;
    int16_t    maximum_ = 0;
    int32_t    span_ = 100000;
    int64_t    scroll_numerator_ = 0;
    bool       skip_next_line_ = false;
};

} // namespace lacon
#endif
