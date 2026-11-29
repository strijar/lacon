#include "widgets/waterfall.hpp"
#include "widgets/button.hpp"
#include "widgets/label.hpp"
#include "common/sdl_app.hpp"
#include <cmath>
#include <cstdio>
#include <new>

using namespace lacon;
using P = StyleProperty;

class Window : public Object {
  public:
    explicit Window(const Font &font) noexcept {
        if (!set_size(840, 460) || !set_local_style(P::BgColor, Color::hex(0x101923)) ||
            !set_local_style(P::BgOpacity, 255) || !set_local_style(P::TextColor, Color::hex(0xe1e9f0)) ||
            !set_local_style(P::TextFont, &font))
            return;

        waterfall_ = new (std::nothrow) Waterfall(this);

        if (!waterfall_ || !waterfall_->set_position(20, 80) || !waterfall_->set_size(800, 240) ||
            !waterfall_->set_range(-100, -10) || !waterfall_->set_span(48000) ||
            !waterfall_->set_data_size(800, 240) || !apply_palette())
            return;

        // Seed enough history to show the ring immediately, even in short runs.

        for (unsigned i = 0; i < 260; ++i) {
            if (!append_line())
                return;
        }

        if (!caption(*this, "Waterfall / 800 bins / 48 kHz span / -100 ... -10 dB", 20, 16, 800) ||
            !caption(*this, "Newest row at top. Palette changes affect new rows only.", 20, 47, 800) ||
            !caption(*this, "Synthetic data, no FFT. Tab / Enter or mouse; Ctrl+Q closes.", 20, 405, 800))
            return;

        Button *palette = button("Palette", 20);
        Button *left = button("Shift +6 kHz", 180);
        Button *pause = button("Pause / run", 340);
        Button *clear = button("Clear", 500);
        Button *right = button("Shift -6 kHz", 660);

        if (!palette || !left || !pause || !clear || !right ||
            !palette->add_event_handler<&Window::on_palette>(EventCode::Clicked, this) ||
            !left->add_event_handler<&Window::on_left>(EventCode::Clicked, this) ||
            !pause->add_event_handler<&Window::on_pause>(EventCode::Clicked, this) ||
            !clear->add_event_handler<&Window::on_clear>(EventCode::Clicked, this) ||
            !right->add_event_handler<&Window::on_right>(EventCode::Clicked, this))
            return;

        ready_ = update_layout();
    }

    bool ready() const noexcept {
        return ready_;
    }

    bool update(uint32_t now) noexcept {
        if (paused_ || (started_ && uint32_t(now - previous_) < 33))
            return true;

        previous_ = now;
        started_ = true;
        return append_line();
    }

    static bool tick(void *context, uint32_t now) {
        return static_cast<Window *>(context)->update(now);
    }

  private:
    static bool caption(Object &parent, const char *text, int32_t x, int32_t y, int32_t width) noexcept {
        auto *label = new (std::nothrow) Label(&parent);

        return label && label->set_text(text) && label->set_position(x, y) && label->set_size(width, 28);
    }

    Button *button(const char *text, int32_t x) noexcept {
        auto *result = new (std::nothrow) Button(this);

        if (!result || !result->set_position(x, 345) || !result->set_size(150, 42) ||
            !result->set_local_style(P::BgColor, Color::hex(0x285780)) ||
            !result->set_local_style(P::BgOpacity, 255) || !result->set_local_style(P::Radius, 8) ||
            !caption(*result, text, 8, 8, 134))
            return nullptr;
        return result;
    }

    bool append_line() noexcept {
        const double t = frame_++ * 0.033;
        float        data[1024];

        for (unsigned i = 0; i < 1024; ++i) {
            const double x = double(i) / 1024;
            const double a = (x - 0.28 - 0.07 * std::sin(t * 0.7)) / 0.025;
            const double b = (x - 0.70 - 0.10 * std::sin(t * 0.4)) / 0.045;

            data[i] = float(-91 + 3 * std::sin(i * 1.9 + t * 7) + 66 * std::exp(-a * a) + 49 * std::exp(-b * b));
        }

        return waterfall_->add_data(data, 1024);
    }

    bool apply_palette() noexcept {
        Gradient gradient;

        if (alternate_) {
            if (!gradient.add_stop(0, Color::hex(0x000000)) ||
                !gradient.add_stop(255, Color::hex(0xffffff)))
                return false;
        } else if (!gradient.add_stop(0, Color::hex(0x000000)) || !gradient.add_stop(60, Color::hex(0x142c86)) || !gradient.add_stop(120, Color::hex(0x20b6cf)) || !gradient.add_stop(190, Color::hex(0xffc040)) || !gradient.add_stop(255, Color::hex(0xffffff))) {
            return false;
        }

        return waterfall_->set_gradient(gradient);
    }

    void on_palette(Event &) noexcept {
        alternate_ = !alternate_;
        apply_palette();
    }

    void on_left(Event &) noexcept {
        waterfall_->scroll_data(6000);
    }

    void on_right(Event &) noexcept {
        waterfall_->scroll_data(-6000);
    }

    void on_pause(Event &) noexcept {
        paused_ = !paused_;
    }

    void on_clear(Event &) noexcept {
        waterfall_->clear_data();
    }

    Waterfall *waterfall_ = nullptr;
    uint32_t   frame_ = 0;
    bool       alternate_ = false;
    uint32_t   previous_ = 0;
    bool       started_ = false;
    bool       paused_ = false;
    bool       ready_ = false;
};

int main(int argc, char **argv) {
    examples::SdlOptions options;

    if (!examples::parse_sdl_options(argc, argv, options))
        return 1;

    Font   font(options.font_path, 17);
    Window root(font);

    if (!font.valid() || !root.ready())
        return 1;

    const int result = examples::run_sdl(root, "Lacon / Waterfall", 840, 460, options.frame_limit, Window::tick, &root);

    if (!result)
        std::puts("waterfall SDL example: OK");
    return result;
}
