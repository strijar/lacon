/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/draw/lv_draw_buf.h/c: init/create, reshape, goto_xy, clear, buf_copy. */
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

#include "draw_buffer.hpp"

#include <cstring>
#include <new>

namespace lacon {

static bool layout(uint32_t width, uint32_t height, ColorFormat format, size_t &stride, size_t &size) noexcept {
    const size_t pixel_bytes = bytes_per_pixel(format);

    if (!width || !height || width > uint32_t(coord_max) || height > uint32_t(coord_max) || !pixel_bytes)
        return false;

    if (width > SIZE_MAX / pixel_bytes)
        return false;

    const size_t row_bytes = size_t(width) * pixel_bytes;

    if (stride == 0)
        stride = row_bytes;
    if (stride < row_bytes || stride > SIZE_MAX / height)
        return false;

    size = stride * height;
    return true;
}

// Subtraction avoids address+size overflow; pointers refer to valid caller storage.
static bool overlap(const void *a, size_t a_size, const void *b, size_t b_size) noexcept {
    const uintptr_t first = reinterpret_cast<uintptr_t>(a);
    const uintptr_t second = reinterpret_cast<uintptr_t>(b);

    return first <= second ? second - first < a_size : first - second < b_size;
}

static bool inside(const Area &area, uint32_t width, uint32_t height) noexcept {
    return area.x1 >= 0 && area.y1 >= 0 && area.x2 >= area.x1 && area.y2 >= area.y1 &&
           uint32_t(area.x2) < width && uint32_t(area.y2) < height;
}

DrawBuffer::~DrawBuffer() noexcept {
    reset();
}

bool DrawBuffer::allocate(uint32_t width, uint32_t height, ColorFormat format, size_t stride) noexcept {
    size_t size = 0;

    if (!layout(width, height, format, stride, size))
        return false;

    auto *data = static_cast<uint8_t *>(::operator new(size, std::nothrow));

    if (!data)
        return false;

    reset();
    data_ = data;
    capacity_ = size;
    stride_ = stride;
    width_ = width;
    height_ = height;
    format_ = format;
    owned_ = true;

    return true;
}

bool DrawBuffer::attach(void *data, size_t capacity, uint32_t width, uint32_t height, ColorFormat format, size_t stride) noexcept {
    size_t size = 0;

    if (!data || !layout(width, height, format, stride, size) || size > capacity)
        return false;

    if (owned_ && overlap(data_, capacity_, data, capacity))
        return false;

    reset();
    data_ = static_cast<uint8_t *>(data);
    capacity_ = capacity;
    stride_ = stride;
    width_ = width;
    height_ = height;
    format_ = format;

    return true;
}

bool DrawBuffer::reshape(uint32_t width, uint32_t height, ColorFormat format, size_t stride) noexcept {
    size_t size = 0;

    if (!data_ || !layout(width, height, format, stride, size) || size > capacity_)
        return false;

    width_ = width;
    height_ = height;
    format_ = format;
    stride_ = stride;

    return true;
}

void DrawBuffer::reset() noexcept {
    if (owned_)
        ::operator delete(data_);

    data_ = nullptr;
    capacity_ = 0;
    stride_ = 0;
    width_ = 0;
    height_ = 0;
    format_ = ColorFormat::RGB565;
    owned_ = false;
}

const uint8_t *DrawBuffer::pixel(uint32_t x, uint32_t y) const noexcept {
    if (x >= width_ || y >= height_)
        return nullptr;

    return data_ + size_t(y) * stride_ + size_t(x) * bytes_per_pixel(format_);
}

uint8_t *DrawBuffer::pixel(uint32_t x, uint32_t y) noexcept {
    return const_cast<uint8_t *>(static_cast<const DrawBuffer *>(this)->pixel(x, y));
}

void DrawBuffer::clear() noexcept {
    if (data_)
        std::memset(data_, 0, stride_ * height_);
}

void DrawBuffer::clear(const Area &area) noexcept {
    if (!data_)
        return;

    const Area bounds { 0, 0, int32_t(width_) - 1, int32_t(height_) - 1 };
    Area       clipped;

    if (!bounds.intersect(area, clipped))
        return;

    const size_t row_bytes = size_t(clipped.width()) * bytes_per_pixel(format_);

    for (int32_t y = clipped.y1; y <= clipped.y2; ++y)
        std::memset(pixel(uint32_t(clipped.x1), uint32_t(y)), 0, row_bytes);
}

bool DrawBuffer::copy_from(const DrawBuffer &source, const Area &source_area, const Area &destination_area) noexcept {
    if (format_ != source.format_ || !inside(source_area, source.width_, source.height_) ||
        !inside(destination_area, width_, height_))
        return false;

    if (source_area.width() != destination_area.width() || source_area.height() != destination_area.height())
        return false;

    if (overlap(data_, capacity_, source.data_, source.capacity_))
        return false;

    const size_t row_bytes = size_t(source_area.width()) * bytes_per_pixel(format_);

    for (int32_t y = 0; y < source_area.height(); ++y) {
        std::memcpy(pixel(uint32_t(destination_area.x1), uint32_t(destination_area.y1 + y)), source.pixel(uint32_t(source_area.x1), uint32_t(source_area.y1 + y)), row_bytes);
    }

    return true;
}

} // namespace lacon
