/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/libs/libpng/lv_libpng.c, decode_png: simplified read API, BGRA output,
 * owned decoded draw buffer and cleanup. No indexed output, cache or registry.
 * File input uses libpng's stdio entry point instead of LVGL's filesystem. */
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

#include "png.hpp"

#if LACON_USE_PNG
#include <png.h>
#include <new>

#if !defined(PNG_SIMPLIFIED_READ_SUPPORTED) || !defined(PNG_STDIO_SUPPORTED)
#error "Lacon requires libpng simplified read and stdio support"
#endif

#endif

namespace lacon {

#if LACON_USE_PNG

// The caller frees png_image on every path, including failed begin/finish calls.

static DrawBuffer *finish_decode(png_image &image) noexcept {
    if (!image.width || !image.height || image.width > uint32_t(coord_max) ||
        image.height > uint32_t(coord_max) || image.width > uint32_t(INT32_MAX) / 4)
        return nullptr;

    auto *buffer = new (std::nothrow) DrawBuffer;

    if (!buffer)
        return nullptr;

    image.format = PNG_FORMAT_BGRA;
    if (!buffer->allocate(image.width, image.height, ColorFormat::ARGB8888) ||
        !png_image_finish_read(&image, nullptr, buffer->data(), png_int_32(buffer->stride()), nullptr)) {
        delete buffer;
        return nullptr;
    }

    return buffer;
}

DrawBuffer *load_png(const char *path) noexcept {
    if (!path || !*path)
        return nullptr;

    png_image image {};

    image.version = PNG_IMAGE_VERSION;

    const bool  ready = png_image_begin_read_from_file(&image, path) != 0;
    DrawBuffer *buffer = ready ? finish_decode(image) : nullptr;

    png_image_free(&image);
    return buffer;
}

DrawBuffer *decode_png(const void *data, size_t size) noexcept {
    if (!data || !size)
        return nullptr;

    png_image image {};

    image.version = PNG_IMAGE_VERSION;

    const bool  ready = png_image_begin_read_from_memory(&image, data, size) != 0;
    DrawBuffer *buffer = ready ? finish_decode(image) : nullptr;

    png_image_free(&image);
    return buffer;
}

#else

DrawBuffer *load_png(const char *path) noexcept {
    (void) path;
    return nullptr;
}

DrawBuffer *decode_png(const void *data, size_t size) noexcept {
    (void) data;
    (void) size;
    return nullptr;
}

#endif

} // namespace lacon
