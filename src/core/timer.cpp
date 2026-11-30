/* Adapted from LVGL 9.5 e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/misc/lv_timer.c (handler, execution, remaining time),
 * src/tick/lv_tick.c (unsigned elapsed milliseconds). */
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

#include "timer.hpp"

namespace lacon {

TimerScheduler::TimerScheduler(TickCallback &tick, void *context) noexcept
    : tick_(&tick), context_(context) {
}

uint32_t TimerScheduler::now() const noexcept {
    return tick_(context_);
}

uint32_t TimerScheduler::handle() noexcept {
    if (running_)
        return 1;

    running_ = true;

    do {
        changed_ = false;
        deleted_ = false;

        for (Timer *timer = first_; timer;) {
            Timer *next = timer->next_;

            if (!timer->paused_) {
                if (timer->remaining(now()) == 0) {
                    const int32_t count = timer->repeat_count_;

                    if (count > 0)
                        --timer->repeat_count_;

                    timer->last_run_ = now();
                    timer->ready_ = false;

                    if (timer->callback_ && count != 0)
                        timer->callback_(*timer, timer->context_);
                }

                // A callback may have deleted this timer, even as part of an
                // owner's destruction. Do not inspect it after any deletion.

                if (!deleted_ && timer->repeat_count_ == 0)
                    timer->paused_ = true;
            }

            if (changed_)
                break;

            timer = next;
        }
    } while (changed_);

    uint32_t       delay = no_timer_ready;
    const uint32_t tick = now();

    for (Timer *timer = first_; timer; timer = timer->next_) {
        if (!timer->paused_) {
            const uint32_t remaining = timer->remaining(tick);

            if (remaining < delay)
                delay = remaining;
        }
    }

    running_ = false;
    return delay;
}

Timer::Timer(TimerScheduler &scheduler, uint32_t period, TimerCallback callback, void *context) noexcept
    : scheduler_(scheduler), callback_(callback), context_(context), period_(period), last_run_(scheduler.now()) {
    next_ = scheduler_.first_;

    if (next_)
        next_->previous_ = this;

    scheduler_.first_ = this;
    scheduler_.changed_ = true;
}

Timer::~Timer() noexcept {
    if (previous_)
        previous_->next_ = next_;
    else
        scheduler_.first_ = next_;

    if (next_)
        next_->previous_ = previous_;

    scheduler_.changed_ = true;
    scheduler_.deleted_ = true;
}

void Timer::set_callback(TimerCallback callback, void *context) noexcept {
    callback_ = callback;
    context_ = context;
}

void Timer::set_period(uint32_t period) noexcept {
    period_ = period;
}

void Timer::reset() noexcept {
    last_run_ = scheduler_.now();
    ready_ = false;
}

void Timer::ready() noexcept {
    // Keep readiness explicit: backdating last_run by period+1 overflows for
    // UINT32_MAX and can lose readiness near a complete tick wrap.

    ready_ = true;
}

bool Timer::set_repeat_count(int32_t count) noexcept {
    if (count < -1)
        return false;

    repeat_count_ = count;
    return true;
}

uint32_t Timer::remaining(uint32_t now) const noexcept {
    const uint32_t elapsed = now - last_run_;

    if (ready_ || elapsed >= period_)
        return 0;

    return period_ - elapsed;
}

} // namespace lacon
