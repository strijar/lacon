#include "common/sdl_app.hpp"
#include "core/timer.hpp"
#include "widgets/button.hpp"
#include "widgets/label.hpp"

#include <SDL.h>
#include <cstdio>
#include <new>

using namespace lacon;
using P = StyleProperty;

class Window : public Object {
  public:
    Window(Font &font, TimerScheduler &scheduler) noexcept
        : pulse_(scheduler, 250, pulse, this), limited_(scheduler, 1000, limited, this) {
        limited_.set_repeat_count(5);

        if (!set_size(700, 330) || !set_local_style(P::BgColor, Color::hex(0x182330)) ||
            !set_local_style(P::BgOpacity, 255))
            return;

        if (!label(font, *this, "Timers: 250 ms pulse / five 1 s callbacks", 24, 20, 650))
            return;

        status_ = label(font, *this, "", 24, 70, 650);
        marker_ = new (std::nothrow) Object(this);

        if (!status_ || !marker_ || !marker_->set_position(24, 125) || !marker_->set_size(32, 32) ||
            !marker_->set_local_style(P::BgColor, Color::hex(0x38c9ae)) || !marker_->set_local_style(P::BgOpacity, 255))
            return;

        const char *captions[] = { "Pause/resume", "Ready", "Reset", "Replay five" };

        for (unsigned i = 0; i < 4; ++i) {
            auto *button = new (std::nothrow) Button(this);

            if (!button || !button->set_position(24 + 168 * i, 200) || !button->set_size(156, 44) ||
                !button->set_local_style(P::BgColor, Color::hex(0x365978)) || !button->set_local_style(P::BgOpacity, 255) ||
                !label(font, *button, captions[i], 8, 8, 144))
                return;

            buttons_[i] = button;

            if (!button->add_event_handler<&Window::clicked>(EventCode::Clicked, this))
                return;
        }

        if (!label(font, *this, "Ready/reset affect pulse; replay restarts the five-call timer.", 24, 270, 650))
            return;

        ok_ = update_status() && update_layout();
    }

    bool valid() const noexcept {
        return ok_;
    }

  private:
    static Label *label(Font &font, Object &parent, const char *text, int32_t x, int32_t y, int32_t width) noexcept {
        auto *result = new (std::nothrow) Label(&parent);

        if (!result || !result->set_font(font) || !result->set_text(text) || !result->set_position(x, y) ||
            !result->set_size(width, 32) || !result->set_local_style(P::TextColor, Color::hex(0xffffff)))
            return nullptr;

        return result;
    }

    bool update_status() noexcept {
        char text[160];

        std::snprintf(text, sizeof(text), "Pulse: %u (%s)     Finite: %u/5 (%s)", pulses_, pulse_.paused() ? "paused" : "running", calls_, limited_.repeat_count() ? "running" : "finished");
        return status_->set_text(text);
    }

    static void pulse(Timer &, void *context) noexcept {
        auto &self = *static_cast<Window *>(context);

        ++self.pulses_;
        self.ok_ = self.ok_ && self.marker_->set_position(24 + (self.pulses_ % 20) * 32, 125) && self.update_status();
    }

    static void limited(Timer &, void *context) noexcept {
        auto &self = *static_cast<Window *>(context);

        ++self.calls_;
        self.ok_ = self.ok_ && self.update_status();
    }

    void clicked(Event &event) noexcept {
        if (event.target() == buttons_[0]) {
            if (pulse_.paused())
                pulse_.resume();
            else
                pulse_.pause();
        } else if (event.target() == buttons_[1]) {
            pulse_.ready();
        } else if (event.target() == buttons_[2]) {
            pulse_.reset();
        } else {
            calls_ = 0;
            limited_.set_repeat_count(5);
            limited_.reset();
            limited_.resume();
        }

        ok_ = ok_ && update_status();
    }

    Timer    pulse_;
    Timer    limited_;
    Label   *status_ = nullptr;
    Object  *marker_ = nullptr;
    Button  *buttons_[4] = {};
    unsigned pulses_ = 0;
    unsigned calls_ = 0;
    bool     ok_ = false;
};

static uint32_t ticks(void *) noexcept {
    return SDL_GetTicks();
}

struct Update {
    TimerScheduler &scheduler;
    Window         &window;
};

static bool update(void *context, uint32_t) noexcept {
    auto &state = *static_cast<Update *>(context);

    state.scheduler.handle();
    return state.window.valid();
}

int main(int argc, char **argv) {
    examples::SdlOptions options;

    if (!examples::parse_sdl_options(argc, argv, options))
        return 1;

    Font font(options.font_path, 18);

    if (!font.valid())
        return 1;

    TimerScheduler scheduler(ticks);
    Window         root(font, scheduler);
    Update         state { scheduler, root };

    if (!root.valid())
        return 1;

    const int result = examples::run_sdl(root, "Lacon Timers", 700, 330, options.frame_limit, update, &state);

    if (!result)
        std::puts("timers SDL example: OK");

    return result;
}
