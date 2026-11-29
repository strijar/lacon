/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/drivers/sdl/lv_sdl_keyboard.c (control keys and committed UTF-8 input). */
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

#include "sdl_keyboard_input.hpp"
#include <SDL.h>

namespace lacon {

namespace {

uint32_t translate(SDL_Keycode symbol, uint16_t modifiers) noexcept {
    switch (symbol) {
        case SDLK_RIGHT:
            return uint32_t(Key::Right);

        case SDLK_LEFT:
            return uint32_t(Key::Left);

        case SDLK_UP:
            return uint32_t(Key::Up);

        case SDLK_DOWN:
            return uint32_t(Key::Down);

        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            return uint32_t(Key::Enter);

        case SDLK_ESCAPE:
            return uint32_t(Key::Escape);

        case SDLK_TAB:
            return uint32_t(modifiers & KMOD_SHIFT ? Key::Previous : Key::Next);

        case SDLK_PAGEDOWN:
            return uint32_t(Key::Next);

        case SDLK_PAGEUP:
            return uint32_t(Key::Previous);

        case SDLK_HOME:
            return uint32_t(Key::Home);

        case SDLK_END:
            return uint32_t(Key::End);

        case SDLK_DELETE:
            return uint32_t(Key::Delete);

        case SDLK_BACKSPACE:
            return uint32_t(Key::Backspace);

        default:
            return 0; // Printable characters arrive only through SDL_TEXTINPUT.
    }
}

}
void SdlKeyboardInput::handle_event(const SDL_Event &event) noexcept {
    if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
        cancel();
        last_key_ = 0;
        return;
    }

    if (event.type == SDL_TEXTINPUT) {
        submit_text(event.text.text);
        return;
    }

    if (event.type == SDL_KEYDOWN) {
        const uint32_t key = translate(event.key.keysym.sym, event.key.keysym.mod);

        if (!key)
            return;
        last_key_ = key;
        last_symbol_ = event.key.keysym.sym;
        if (!submit(key, true))
            cancel();
    } else if (event.type == SDL_KEYUP && event.key.keysym.sym == last_symbol_ && last_key_) {
        const uint32_t key = last_key_;

        last_key_ = 0;
        if (!submit(key, false))
            cancel();
    }
}

} // namespace lacon
