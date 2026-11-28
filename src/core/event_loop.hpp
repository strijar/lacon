#ifndef LACON_CORE_EVENT_LOOP_HPP
#define LACON_CORE_EVENT_LOOP_HPP

namespace lacon {

// Platform event processing boundary. SDL routing follows LVGL's
// sdl_event_handler -> input driver -> lv_indev_read separation.
// This C++ interface is not a replacement for LVGL's timer scheduler.

class EventLoop {
  public:
    virtual ~EventLoop() noexcept = default;

    // Process available platform events without waiting for new events.
    // true means the application can continue, even if no event was available.
    // false means stop the application loop (shutdown or backend failure).
    // Calls are single-threaded and nonrecursive. Callbacks must not destroy
    // the loop or its platform resources while poll() is executing.
    // No implicit display refresh, presentation or frame pacing.

    virtual bool poll() noexcept = 0;
};

} // namespace lacon
#endif // LACON_CORE_EVENT_LOOP_HPP
