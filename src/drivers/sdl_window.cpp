/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/drivers/sdl/lv_sdl_sw.c (texture upload/presentation/resource cleanup),
 * lv_sdl_window.c (window creation/lifecycle). */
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

#include "sdl_window.hpp"
#include "draw/draw.hpp"

#include <SDL.h>
#include <climits>

namespace lacon {

SdlWindow::SdlWindow(const char *title, uint32_t width, uint32_t height) noexcept
    : width_(width), height_(height) {
    if (!title || !width || !height || width > uint32_t(INT_MAX / 4) || height > uint32_t(coord_max)) {
        SDL_SetError("Invalid Lacon window title or dimensions");
        return;
    }
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0)
        return;

    video_initialized_ = true;
    window_ = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, int(width), int(height), SDL_WINDOW_SHOWN);

    if (!window_)
        return;

    // Same LVGL SDL software-display path, no SDL drawing of Lacon primitives.
    renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);

    if (!renderer_)
        return;

    // RGB565 is a native-endian word; BGRA32 describes the legacy byte layout.
    const Uint32 format = render_target_format() == ColorFormat::RGB565 ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_BGRA32;

    texture_ = SDL_CreateTexture(renderer_, format, SDL_TEXTUREACCESS_STATIC, int(width), int(height));

    if (!texture_)
        return;

    if (SDL_SetTextureBlendMode(texture_, SDL_BLENDMODE_NONE) != 0) {
        SDL_DestroyTexture(texture_);
        texture_ = nullptr;
    }
}

SdlWindow::~SdlWindow() noexcept {
    if (texture_)
        SDL_DestroyTexture(texture_);

    if (renderer_)
        SDL_DestroyRenderer(renderer_);

    if (window_)
        SDL_DestroyWindow(window_);

    if (video_initialized_)
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

bool SdlWindow::flush(const Area &area, const DrawBuffer &buffer, Point buffer_origin) noexcept {
    if (!valid() || closed_ || buffer.empty() ||
        (render_target_format() == ColorFormat::RGB565 ? buffer.format() != ColorFormat::RGB565 : (buffer.format() != ColorFormat::XRGB8888 && buffer.format() != ColorFormat::ARGB8888)) ||
        buffer.stride() > size_t(INT_MAX) || area.empty())
        return false;

    const Area bounds { 0, 0, int32_t(width_) - 1, int32_t(height_) - 1 };

    if (!bounds.contains(area))
        return false;

    const int64_t x = int64_t(area.x1) - buffer_origin.x;
    const int64_t y = int64_t(area.y1) - buffer_origin.y;

    if (x < 0 || y < 0 || x + area.width() > buffer.width() || y + area.height() > buffer.height())
        return false;

    const SDL_Rect rectangle { area.x1, area.y1, area.width(), area.height() };

    if (SDL_UpdateTexture(texture_, &rectangle, buffer.pixel(uint32_t(x), uint32_t(y)), int(buffer.stride())) != 0)
        return false;

    uploaded_ = true;
    return true;
}

bool SdlWindow::present() noexcept {
    if (!valid() || !uploaded_ || closed_)
        return false;

    if (SDL_RenderClear(renderer_) != 0 || SDL_RenderCopy(renderer_, texture_, nullptr, nullptr) != 0)
        return false;

    SDL_RenderPresent(renderer_); // SDL2 has no return status for this operation.
    return true;
}

void SdlWindow::handle_event(const SDL_Event &event) noexcept {
    if (event.type == SDL_QUIT ||
        (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE))
        closed_ = true;
}

} // namespace lacon
