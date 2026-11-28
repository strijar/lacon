// LVGL SDL mouse adaptation; provenance and MIT notice: sdl_pointer_input.cpp.
#ifndef LACON_DRIVERS_SDL_POINTER_INPUT_HPP
#define LACON_DRIVERS_SDL_POINTER_INPUT_HPP

#include "input/pointer_input.hpp"

union SDL_Event;

namespace lacon {

class SdlEventLoop;

// SDL mouse driver; owns the core pointer state, never reads the SDL queue.
// Display must outlive this driver. No allocation; one thread.
// Event::param() points to the contained PointerInput during callbacks.
class SdlPointerInput {
  public:
    explicit SdlPointerInput(Display &display) noexcept;
    SdlPointerInput(const SdlPointerInput &) = delete;
    SdlPointerInput &operator=(const SdlPointerInput &) = delete;
    SdlPointerInput(SdlPointerInput &&) = delete;
    SdlPointerInput &operator=(SdlPointerInput &&) = delete;

    bool valid() const noexcept {
        return pointer_.valid();
    }

  private:
    friend class SdlEventLoop;
    void handle_event(const SDL_Event &event) noexcept;
    void cancel() noexcept;

    PointerInput pointer_;
};

} // namespace lacon
#endif
