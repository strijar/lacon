#include "common/sdl_app.hpp"
#include "widgets/switch.hpp"
#include "widgets/button.hpp"
#include "widgets/label.hpp"
#include <new>
#include <cstdio>

using namespace lacon;
using P = StyleProperty;

class Window : public Object {
  public:
    explicit Window(Font &font) noexcept
        : font_(font) {
        if (!set_size(680, 350) || !set_local_style(P::BgColor, Color::hex(0x182330)) ||
            !set_local_style(P::BgOpacity, 255))
            return;
        if (!label(*this, "Switch: Checked state / click / disabled", 24, 20, 630))
            return;
        status_ = label(*this, "", 24, 65, 630);
        if (!status_)
            return;

        const char *captions[] = { "Click to toggle", "Disabled / ON", "Vertical" };
        for (unsigned i = 0; i < 3; ++i) {
            switches_[i] = new (std::nothrow) Switch(this);
            Switch *sw = switches_[i];

            if (!sw || !sw->set_position(50 + 220 * i, 140) || !sw->set_size(i == 2 ? 36 : 90, i == 2 ? 90 : 36) ||
                !decorate(*sw) || !sw->add_event_handler<&Window::changed>(EventCode::ValueChanged, this) ||
                !label(*this, captions[i], 35 + 220 * i, 240, 210))
                return;
        }
        switches_[1]->set_checked(true);
        switches_[1]->set_state(switches_[1]->state() | State::Disabled);

        auto *button = new (std::nothrow) Button(this);

        if (!button || !button->set_position(24, 290) || !button->set_size(350, 40) ||
            !button->set_local_style(P::BgColor, Color::hex(0x365978)) || !button->set_local_style(P::BgOpacity, 255) ||
            !button->add_event_handler<&Window::set_from_code>(EventCode::Clicked, this) ||
            !label(*button, "Set first from code (no event)", 10, 5, 330))
            return;
        ready_ = update_status() && update_layout();
    }

    bool ready() const noexcept {
        return ready_;
    }

  private:
    Label *label(Object &parent, const char *text, int32_t x, int32_t y, int32_t w) noexcept {
        auto *result = new (std::nothrow) Label(&parent);

        if (!result || !result->set_font(font_) || !result->set_text(text) || !result->set_position(x, y) ||
            !result->set_size(w, 30) || !result->set_local_style(P::TextColor, Color::hex(0xffffff)))
            return nullptr;
        return result;
    }

    bool decorate(Switch &sw) noexcept {
        const Part     parts[] = { Part::Main, Part::Indicator, Part::Knob };
        const uint32_t colors[] = { 0x445467, 0x28a68f, 0xf5f8fc };

        for (unsigned i = 0; i < 3; ++i) {
            const StyleSelector selector { parts[i], State::Default };

            if (!sw.set_local_style(P::BgColor, Color::hex(colors[i]), selector) ||
                !sw.set_local_style(P::BgOpacity, i == 1 ? 0 : 255, selector) ||
                !sw.set_local_style(P::Radius, coord_max, selector))
                return false;
        }
        const P sides[] = { P::PadLeft, P::PadRight, P::PadTop, P::PadBottom };

        for (P side : sides) {
            if (!sw.set_local_style(side, -4, { Part::Knob, State::Default }))
                return false;
        }
        return sw.set_local_style(P::BgOpacity, 255, { Part::Indicator, State::Checked }) &&
               sw.set_local_style(P::BgColor, Color::hex(0xffc56e), { Part::Knob, State::Pressed }) &&
               sw.set_local_style(P::Opacity, 100, { Part::Main, State::Disabled });
    }

    bool update_status() noexcept {
        char text[100];

        std::snprintf(text, sizeof(text), "First: %s    Vertical: %s    ValueChanged: %u", switches_[0]->checked() ? "ON" : "OFF", switches_[2]->checked() ? "ON" : "OFF", changes_);
        return status_->set_text(text);
    }

    void changed(Event &) noexcept {
        ++changes_;
        if (!update_status())
            ready_ = false;
    }

    void set_from_code(Event &) noexcept {
        switches_[0]->set_checked(!switches_[0]->checked());
        if (!update_status())
            ready_ = false;
    }

    Font    &font_;
    Label   *status_ = nullptr;
    Switch  *switches_[3] = {};
    unsigned changes_ = 0;
    bool     ready_ = false;
};

int main(int argc, char **argv) {
    examples::SdlOptions options;

    if (!examples::parse_sdl_options(argc, argv, options))
        return 1;

    Font font(options.font_path, 18);

    if (!font.valid())
        return 1;

    Window root(font);

    if (!root.ready())
        return 1;

    const int result = examples::run_sdl(root, "Lacon Switch", 680, 350, options.frame_limit);

    if (!result)
        std::puts("switch SDL example: OK");
    return result;
}
