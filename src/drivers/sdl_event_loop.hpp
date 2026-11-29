// LVGL SDL event dispatch adaptation; provenance and MIT notice: sdl_event_loop.cpp.
#ifndef LACON_DRIVERS_SDL_EVENT_LOOP_HPP
#define LACON_DRIVERS_SDL_EVENT_LOOP_HPP

#include "core/event_loop.hpp"

namespace lacon {

class SdlWindow;
class SdlPointerInput;
class SdlKeyboardInput;

// Sole consumer of SDL's process-wide event queue. This backend supports one
// window; events belonging to other windows/unsupported devices are discarded.
// A second live loop is invalid, preventing independent consumers stealing events.
// Window and optional pointer/keyboard are borrowed and must outlive the loop. Pointer's Display
// must be the one presented by this window. No allocation; main thread only.

class SdlEventLoop : public EventLoop {
  public:
    explicit SdlEventLoop(SdlWindow &window, SdlPointerInput *input = nullptr, SdlKeyboardInput *keyboard = nullptr) noexcept;
    ~SdlEventLoop() noexcept override;
    SdlEventLoop(const SdlEventLoop &) = delete;
    SdlEventLoop &operator=(const SdlEventLoop &) = delete;
    SdlEventLoop(SdlEventLoop &&) = delete;
    SdlEventLoop &operator=(SdlEventLoop &&) = delete;

    bool valid() const noexcept {
        return active_ == this;
    }

    // Routes window lifecycle, mouse and keyboard; false on closed/invalid window
    // or recursive poll. Quit/close/Ctrl+Q cancel both inputs. Escape quits only
    // without a keyboard; otherwise it is Key::Escape / EventCode::Cancel.
    // Callbacks may delete Objects, but not the loop, window, Display or input.
    // Do not call SDL_PollEvent independently while using this loop.

    bool poll() noexcept override;

  private:
    static SdlEventLoop *active_;
    SdlWindow           &window_;
    SdlPointerInput     *input_;
    SdlKeyboardInput    *keyboard_;
    bool                 polling_ = false;
    bool                 started_text_input_ = false;
};

} // namespace lacon
#endif
