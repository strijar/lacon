/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/drivers/sdl/lv_sdl_mouse.c (event-driven pointer data, leave handling).
 * Retains primary mouse state; no touch, wheel, keyboard or SDL queue ownership. */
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

#include "sdl_pointer_input.hpp"
#include <SDL.h>

namespace lacon {

SdlPointerInput::SdlPointerInput(Display &display) noexcept
    : pointer_(display) {
}

void SdlPointerInput::cancel() noexcept {
    pointer_.cancel();
}

void SdlPointerInput::handle_event(const SDL_Event &event) noexcept {
    if (event.type == SDL_WINDOWEVENT &&
        (event.window.event == SDL_WINDOWEVENT_LEAVE || event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)) {
        cancel();
    } else if ((event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP) && event.button.button == SDL_BUTTON_LEFT) {
        if (!pointer_.update({ event.button.x, event.button.y }, event.type == SDL_MOUSEBUTTONDOWN))
            cancel();
    } else if (event.type == SDL_MOUSEMOTION) {
        if (!pointer_.update({ event.motion.x, event.motion.y }, (event.motion.state & SDL_BUTTON_LMASK) != 0))
            cancel();
    }
}

} // namespace lacon
