#include "common/sdl_app.hpp"
#include "widgets/slider.hpp"
#include "widgets/label.hpp"
#include "widgets/button.hpp"
#include <new>
#include <cstdio>

using namespace lacon;
using P = StyleProperty;

class Window : public Object {
  public:
    explicit Window(Font &font) noexcept
        : font_(font) {
        if (!set_size(720, 420) || !set_local_style(P::BgColor, Color::hex(0x182330)) || !set_local_style(P::BgOpacity, 255))
            return;
        if (!label("Slider: drag, tap, reverse range", 24, 20, 650))
            return;
        values_ = label("", 24, 65, 650);
        if (!values_)
            return;
        for (unsigned i = 0; i < 3; ++i) {
            sliders_[i] = new (std::nothrow) Slider(this);
            Slider *s = sliders_[i];

            if (!s || !s->set_size(i == 2 ? 18 : 360, i == 2 ? 220 : 18) ||
                !s->set_position(i == 2 ? 620 : 70, i == 0 ? 145 : i == 1 ? 245
                                                                          : 120) ||
                !decorate(*s) ||
                !s->add_event_handler<&Window::changed>(EventCode::ValueChanged, this))
                return;
            s->set_range(i == 1 ? 100 : -100, i == 1 ? -100 : 100);
            s->set_value(0);
        }

        if (!label("Horizontal: -100 to 100", 50, 180, 460) ||
            !label("Reversed: 100 to -100", 50, 280, 460))
            return;
        auto *button = new (std::nothrow) Button(this);

        if (!button || !button->set_position(30, 345) || !button->set_size(270, 42) ||
            !button->set_local_style(P::BgOpacity, 255) || !button->set_local_style(P::BgColor, Color::hex(0x365978)) ||
            !button->add_event_handler<&Window::toggle>(EventCode::Clicked, this))
            return;
        auto *caption = new (std::nothrow) Label(button);

        if (!caption || !caption->set_font(font_) || !caption->set_text("Toggle disabled") ||
            !caption->set_position(12, 7) || !caption->set_size(250, 28) ||
            !caption->set_local_style(P::TextColor, Color::hex(0xffffff)))
            return;
        ready_ = update_values() && update_layout();
    }

    bool ready() const noexcept {
        return ready_;
    }

  private:
    Label *label(const char *text, int32_t x, int32_t y, int32_t w) noexcept {
        auto *out = new (std::nothrow) Label(this);

        if (!out || !out->set_font(font_) || !out->set_text(text) || !out->set_position(x, y) ||
            !out->set_size(w, 30) || !out->set_local_style(P::TextColor, Color::hex(0xe9f1fa)))
            return nullptr;
        return out;
    }

    bool decorate(Slider &s) noexcept {
        const Part     parts[] = { Part::Main, Part::Indicator, Part::Knob };
        const uint32_t colors[] = { 0x344456, 0x32b8a0, 0xe2f5ed };

        for (unsigned i = 0; i < 3; ++i) {
            StyleSelector selector { parts[i], State::Default };

            if (!s.set_local_style(P::BgOpacity, 255, selector) || !s.set_local_style(P::BgColor, Color::hex(colors[i]), selector) ||
                !s.set_local_style(P::Radius, coord_max, selector))
                return false;
        }

        const P sides[] = { P::PadLeft, P::PadRight, P::PadTop, P::PadBottom };

        for (P side : sides) {
            if (!s.set_local_style(side, 5, { Part::Knob, State::Default }))
                return false;
        }

        return s.set_local_style(P::BgColor, Color::hex(0xffc56e), { Part::Knob, State::Pressed }) &&
               s.set_local_style(P::Opacity, 100, { Part::Main, State::Disabled });
    }

    bool update_values() noexcept {
        char text[100];

        std::snprintf(text, sizeof(text), "Horizontal: %d    Reversed: %d    Vertical: %d", int(sliders_[0]->value()), int(sliders_[1]->value()), int(sliders_[2]->value()));
        return values_->set_text(text);
    }

    void changed(Event &) noexcept {
        if (!update_values())
            ready_ = false;
    }

    void toggle(Event &) noexcept {
        disabled_ = !disabled_;
        for (Slider *s : sliders_)
            s->set_state(disabled_ ? State::Disabled : State::Default);
    }

    Font   &font_;
    Label  *values_ = nullptr;
    Slider *sliders_[3] = {};
    bool    ready_ = false;
    bool    disabled_ = false;
};

int main(int argc, char **argv) {
    examples::SdlOptions options;

    if (!examples::parse_sdl_options(argc, argv, options))
        return 1;
    Font font(options.font_path, 19);

    if (!font.valid())
        return 1;
    Window window(font);

    if (!window.ready())
        return 1;
    const int result = examples::run_sdl(window, "Lacon Slider", 720, 420, options.frame_limit);

    if (!result)
        std::puts("slider SDL example: OK");
    return result;
}
