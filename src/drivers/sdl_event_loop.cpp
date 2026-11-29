/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/drivers/sdl/lv_sdl_window.c (single SDL_PollEvent loop and driver routing).
 * Explicit borrowed objects replace global display lookup; one window only. */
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

#include "sdl_event_loop.hpp"
#include "sdl_window.hpp"
#include "sdl_pointer_input.hpp"
#include "sdl_keyboard_input.hpp"
#include <SDL.h>

namespace lacon {

SdlEventLoop *SdlEventLoop::active_ = nullptr;

SdlEventLoop::SdlEventLoop(SdlWindow &window, SdlPointerInput *input, SdlKeyboardInput *keyboard) noexcept
    : window_(window), input_(input), keyboard_(keyboard) {
    if (!active_ && window.valid() && !window.closed() && (!input || input->valid()) && (!keyboard || keyboard->valid()))
        active_ = this;

    if (valid() && keyboard_ && !SDL_IsTextInputActive()) {
        SDL_StartTextInput();
        started_text_input_ = true;
    }
}

SdlEventLoop::~SdlEventLoop() noexcept {
    if (started_text_input_)
        SDL_StopTextInput();

    if (active_ == this)
        active_ = nullptr;
}

bool SdlEventLoop::poll() noexcept {
    if (!valid() || window_.closed() || polling_)
        return false;

    polling_ = true;
    const uint32_t window_id = SDL_GetWindowID(window_.window_);
    SDL_Event      event;

    while (SDL_PollEvent(&event)) {
        bool belongs = false;

        switch (event.type) {
            case SDL_QUIT:
                belongs = true;
                break;

            case SDL_WINDOWEVENT:
                belongs = event.window.windowID == window_id;
                break;

            case SDL_KEYUP:
            case SDL_KEYDOWN:
                belongs = event.key.windowID == window_id;
                break;

            case SDL_TEXTINPUT:
                belongs = event.text.windowID == window_id;
                break;

            case SDL_MOUSEBUTTONDOWN:
            case SDL_MOUSEBUTTONUP:
                belongs = event.button.windowID == window_id;
                break;

            case SDL_MOUSEWHEEL:
                belongs = event.wheel.windowID == window_id;
                break;

            case SDL_MOUSEMOTION:
                belongs = event.motion.windowID == window_id;
                break;

            default:
                break;
        }

        if (!belongs)
            continue;

        if (event.type == SDL_KEYDOWN &&
            ((!keyboard_ && event.key.keysym.sym == SDLK_ESCAPE) ||
             (event.key.keysym.sym == SDLK_q && (event.key.keysym.mod & KMOD_CTRL))))
            window_.closed_ = true;
        window_.handle_event(event);

        if (window_.closed()) {
            if (input_)
                input_->cancel();
            if (keyboard_)
                keyboard_->cancel();
            break;
        }

        if (input_)
            input_->handle_event(event);
        if (keyboard_)
            keyboard_->handle_event(event);
    }

    polling_ = false;
    return !window_.closed();
}

} // namespace lacon
