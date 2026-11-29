#include "common/sdl_app.hpp"
#include "widgets/button.hpp"
#include "widgets/label.hpp"
#include "core/gradient.hpp"
#include <cstdio>
#include <new>

using namespace lacon;
using P = StyleProperty;

class Window : public Object {
  public:
    explicit Window(const Font &font) noexcept {
        if (!set_size(840, 660) || !set_local_style(P::BgColor, Color::hex(0x182431)) ||
            !set_local_style(P::BgOpacity, 255) || !set_local_style(P::TextFont, &font) ||
            !set_local_style(P::TextColor, Color::hex(0xffffff)) ||
            !caption("LVGL gradients / stops / rounded masks", 20, 12))
            return;

        for (unsigned i = 0; i < 6; ++i) {
            if (!gradients_[i].add_stop(0, Color::hex(0x22d3ee)) ||
                !gradients_[i].add_stop(100, Color::hex(0x6366f1), i == 5 ? 30 : 255) ||
                !gradients_[i].add_stop(255, Color::hex(0xfb7185)))
                return;
        }

        gradients_[0].set_horizontal();
        gradients_[1].set_vertical();
        gradients_[2].set_linear({ percent(20), percent(20) }, { percent(65), percent(65) }, GradientExtend::Reflect);
        gradients_[3].set_radial({ percent(50), percent(50) }, { percent(95), percent(50) });
        gradients_[3].set_focal({ percent(35), percent(40) }, { percent(35), percent(40) });
        gradients_[4].set_conical({ percent(50), percent(50) }, 0, 120, GradientExtend::Repeat);
        gradients_[5].set_radial({ percent(50), percent(50) }, { percent(75), percent(50) }, GradientExtend::Reflect);

        const char *names[] = { "Horizontal / shared Style", "Vertical / local Style", "Linear / Reflect", "Radial / shifted focus", "Conical / Repeat", "Radial / opacity / clipping" };

        if (!shared_.set_gradient(&gradients_[0]))
            return;

        for (unsigned i = 0; i < 6; ++i) {
            const int32_t x = 20 + (i % 3) * 275, y = 76 + (i / 3) * 215;

            Object *parent = this;

            if (i == 5) {
                parent = new (std::nothrow) Object(this);
                if (!parent || !parent->set_position(x, y) || !parent->set_size(230, 170))
                    return;
            }

            auto *card = new (std::nothrow) Object(parent);

            if (!card || !card->set_position(i == 5 ? -20 : x, i == 5 ? 0 : y) || !card->set_size(250, 170) ||
                !card->set_local_style(P::BgOpacity, 255) || !card->set_local_style(P::Radius, 24) ||
                !card->set_local_style(P::BorderWidth, 2) || !card->set_local_style(P::BorderColor, Color::hex(0xdee5ef)) ||
                !(i == 0 ? card->add_style(shared_) : card->set_gradient(&gradients_[i])) ||
                !caption(names[i], x, y - 28))
                return;
        }

        auto         *toggle = new (std::nothrow) Button(this);
        auto         *text = toggle ? new (std::nothrow) Label(toggle) : nullptr;
        StyleSelector pressed { Part::Main, State::Pressed };

        if (!toggle || !text || !toggle->set_position(20, 515) || !toggle->set_size(520, 56) ||
            !toggle->set_local_style(P::BgOpacity, 255) || !toggle->set_local_style(P::Radius, 16) || !toggle->set_local_style(P::PadLeft, 16) ||
            !toggle->set_local_style(P::PadTop, 14) || !toggle->set_gradient(&gradients_[0]) ||
            !toggle->set_gradient(&gradients_[1], pressed) ||
            !text->set_text("Click / Enter: change the shared gradient") ||
            !text->set_size(490, 32) || !toggle->add_event_handler<&Window::toggle>(EventCode::Clicked, this) ||
            !caption("Clipping follows the original rectangle; gradients do not restart at clip edges.", 20, 605))
            return;
        ready_ = update_layout();
    }

    // Gradient/Style members must outlive their borrowers, including children.
    ~Window() noexcept override {
        while (first_child())
            delete first_child();
    }

    bool ready() const noexcept {
        return ready_;
    }

  private:
    bool caption(const char *text, int32_t x, int32_t y) noexcept {
        auto *label = new (std::nothrow) Label(this);

        return label && label->set_text(text) && label->set_position(x, y) && label->set_size(800, 28);
    }

    void toggle(Event &) noexcept {
        if (gradients_[0].direction() == GradientDirection::Horizontal)
            gradients_[0].set_vertical();
        else
            gradients_[0].set_horizontal();
        invalidate();
    }

    Gradient gradients_[6];
    Style    shared_;
    bool     ready_ = false;
};

int main(int argc, char **argv) {
    examples::SdlOptions options;

    if (!examples::parse_sdl_options(argc, argv, options))
        return 1;

    Font   font(options.font_path, 16);
    Window root(font);

    if (!font.valid() || !root.ready())
        return 1;

    const int result = examples::run_sdl(root, "Lacon / Gradients", 840, 660, options.frame_limit);

    if (result)
        return result;
    std::puts("gradient SDL example: OK");
    return 0;
}
