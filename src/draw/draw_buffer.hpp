// Adapted from LVGL src/draw/lv_draw_buf.h/c; provenance and MIT notice: draw_buffer.cpp.
#ifndef LACON_DRAW_DRAW_BUFFER_HPP
#define LACON_DRAW_DRAW_BUFFER_HPP

#include "core/area.hpp"
#include "core/color.hpp"
#include <stddef.h>

namespace lacon {

// Mutable pixel memory. No rendering, format conversion or implicit allocation.
// One thread; data()/pixel() pointers expire on reset, allocate, attach or destruction.
class DrawBuffer {
  public:
    DrawBuffer() noexcept = default;
    ~DrawBuffer() noexcept;
    DrawBuffer(const DrawBuffer &) = delete;
    DrawBuffer &operator=(const DrawBuffer &) = delete;
    DrawBuffer(DrawBuffer &&) = delete;
    DrawBuffer &operator=(DrawBuffer &&) = delete;

    // Positive dimensions <= coord_max. stride=0 means tightly packed rows,
    // matching LVGL's default stride alignment of 1. Allocation is uninitialized
    // and at least 4-byte aligned (LVGL default). False leaves the buffer intact.

    bool allocate(uint32_t width, uint32_t height, ColorFormat format, size_t stride = 0) noexcept;

    // Borrow writable storage; caller keeps it alive until detached/destruction.
    // No alignment adjustment. capacity must cover stride * height including padding.
    // Cannot attach memory overlapping this buffer's owned allocation.

    bool attach(void *data, size_t capacity, uint32_t width, uint32_t height, ColorFormat format, size_t stride = 0) noexcept;
    void reset() noexcept;

    // Reinterpret existing storage within capacity; no allocation or pixel movement.

    bool reshape(uint32_t width, uint32_t height, ColorFormat format, size_t stride = 0) noexcept;

    uint8_t *data() noexcept {
        return data_;
    }

    const uint8_t *data() const noexcept {
        return data_;
    }

    uint8_t       *pixel(uint32_t x, uint32_t y) noexcept;
    const uint8_t *pixel(uint32_t x, uint32_t y) const noexcept;
    uint32_t       width() const noexcept {
        return width_;
    }

    uint32_t height() const noexcept {
        return height_;
    }

    ColorFormat format() const noexcept {
        return format_;
    } // Meaningful only when nonempty.

    size_t stride() const noexcept {
        return stride_;
    }

    size_t capacity() const noexcept {
        return capacity_;
    }

    bool owns_data() const noexcept {
        return owned_;
    }

    bool empty() const noexcept {
        return data_ == nullptr;
    }

    // Zero bytes, not a color fill. Full clear includes row padding; area clear
    // clips inclusive coordinates to buffer bounds and leaves padding intact.

    void clear() noexcept;
    void clear(const Area &area) noexcept;

    // Row-by-row LVGL copy, same format, equal positive area sizes, fully in bounds.
    // Padding is untouched. Overlapping backing storage is rejected (no memmove).
    // Returns false without writes for invalid input; never allocates.

    bool copy_from(const DrawBuffer &source, const Area &source_area, const Area &destination_area) noexcept;

  private:
    uint8_t    *data_ = nullptr;
    size_t      capacity_ = 0;
    size_t      stride_ = 0;
    uint32_t    width_ = 0;
    uint32_t    height_ = 0;
    ColorFormat format_ = ColorFormat::RGB565;
    bool        owned_ = false;
};

} // namespace lacon
#endif // LACON_DRAW_DRAW_BUFFER_HPP
