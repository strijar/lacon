// LVGL SDL keypad mapping; provenance and MIT notice: sdl_keyboard_input.cpp.
#ifndef LACON_DRIVERS_SDL_KEYBOARD_INPUT_HPP
#define LACON_DRIVERS_SDL_KEYBOARD_INPUT_HPP

#include "input/keyboard_input.hpp"

union SDL_Event;

namespace lacon {

class SdlEventLoop;

// No SDL queue ownership. SdlEventLoop routes this window's keyboard events.

class SdlKeyboardInput : public KeyboardInput {
  public:
    explicit SdlKeyboardInput(Group &group) noexcept
        : KeyboardInput(group) {
    }

  private:
    friend class SdlEventLoop;
    void     handle_event(const SDL_Event &event) noexcept;
    uint32_t last_key_ = 0;

    int32_t  last_symbol_ = 0;
};

} // namespace lacon
#endif
