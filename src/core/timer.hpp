// Adapted from LVGL misc/lv_timer.c and tick/lv_tick.c; MIT notice: timer.cpp.
#ifndef LACON_CORE_TIMER_HPP
#define LACON_CORE_TIMER_HPP

#include <stdint.h>

namespace lacon {

class Timer;

using TimerCallback = void (*)(Timer &, void *);
using TickCallback = uint32_t(void *);

// Single-threaded, non-owning timer list. No allocations or background thread.
// Must outlive its timers and all handle() calls. Tick callback/context are
// borrowed; the callback must only read a monotonic millisecond clock (mod 2^32),
// without throwing, dispatching callbacks or changing timers.

class TimerScheduler {
  public:
    explicit TimerScheduler(TickCallback &tick, void *context = nullptr) noexcept;
    TimerScheduler(const TimerScheduler &) = delete;
    TimerScheduler &operator=(const TimerScheduler &) = delete;

    static constexpr uint32_t no_timer_ready = UINT32_MAX;

    // Run due callbacks synchronously; return milliseconds until the next timer,
    // or no_timer_ready if all timers are paused/absent. Recursive calls return 1.
    // A period of UINT32_MAX can also produce the sentinel-sized delay.
    // Callbacks may create/delete timers, including themselves. They must not
    // destroy this scheduler. List mutations restart traversal, as in LVGL;
    // callbacks must not continually create/ready due timers (especially period 0).

    uint32_t handle() noexcept;

  private:
    friend class Timer;
    uint32_t      now() const noexcept;

    TickCallback *tick_;
    void         *context_;
    Timer        *first_ = nullptr;
    bool          running_ = false;
    bool          changed_ = false;
    bool          deleted_ = false;
};

// Application-owned RAII registration; usable as a member or on the stack.
// Destruction unlinks immediately, without callbacks. No automatic deletion.
// Callback/context are borrowed and must remain valid until replaced or removed.
// After deleting the current timer/its owner, a callback must not access them.
// Callbacks must not throw. All operations, including pause(), belong to the
// scheduler's single thread. Elapsed intervals must be shorter than 2^32 ms;
// reset after longer suspension. Missed periods are not replayed.

class Timer {
  public:
    Timer(TimerScheduler &scheduler, uint32_t period, TimerCallback callback, void *context = nullptr) noexcept;
    ~Timer() noexcept;
    Timer(const Timer &) = delete;
    Timer &operator=(const Timer &) = delete;

    void     set_callback(TimerCallback callback, void *context = nullptr) noexcept;
    void     set_period(uint32_t period) noexcept;

    uint32_t period() const noexcept {
        return period_;
    }

    // Resume and period changes preserve last_run; overdue timers run on handle.
    // Reset starts a new period; ready makes the next handle eligible. Neither
    // changes pause/repeat state. Period 0 is due on every normal list pass.

    void pause() noexcept {
        paused_ = true;
    }

    void resume() noexcept {
        paused_ = false;
    }

    bool paused() const noexcept {
        return paused_;
    }

    void reset() noexcept;
    void ready() noexcept;

    // -1: forever (default), 0: no more calls, positive: remaining calls.
    // Values below -1 are rejected unchanged. Setting a count does not resume.
    // Count is decremented before callback; exhaustion pauses, never deletes.

    bool    set_repeat_count(int32_t count) noexcept;
    int32_t repeat_count() const noexcept {
        return repeat_count_;
    }

  private:
    friend class TimerScheduler;
    uint32_t        remaining(uint32_t now) const noexcept;

    TimerScheduler &scheduler_;
    Timer          *previous_ = nullptr;
    Timer          *next_ = nullptr;
    TimerCallback   callback_;
    void           *context_;
    uint32_t        period_;
    uint32_t        last_run_;
    int32_t         repeat_count_ = -1;
    bool            paused_ = false;
    bool            ready_ = false;
};

} // namespace lacon
#endif
