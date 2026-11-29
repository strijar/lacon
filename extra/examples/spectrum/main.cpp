#include "widgets/spectrum.hpp"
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

        spectrum_ = new (std::nothrow) Spectrum(this);

        if (!spectrum_ || !spectrum_->set_position(20, 80) || !spectrum_->set_size(800, 240) ||
            !spectrum_->set_range(-100, -10) || !spectrum_->set_span(48000) || !spectrum_->set_data_size(400) ||
            !spectrum_->set_peak_speed(0.8f) || !spectrum_->set_local_style(P::BgColor, Color::hex(0x192a3b)) ||
            !spectrum_->set_local_style(P::BgOpacity, 255) || !spectrum_->set_local_style(P::PadTop, 8) ||
            !spectrum_->set_local_style(P::PadBottom, 8) ||
            !spectrum_->set_local_style(P::LineColor, Color::hex(0xffc557), { Part::Indicator }) ||
            !spectrum_->set_local_style(P::LineWidth, 2, { Part::Indicator }) ||
            !spectrum_->set_local_style(P::LineColor, Color::hex(0xc16f50), { Spectrum::PeakPart }) ||
            !spectrum_->set_local_style(P::LineWidth, 1, { Spectrum::PeakPart }))
            return;

        spectrum_->set_peak(true);
        spectrum_->set_peak_hold(700);

        if (!caption(*this, "Spectrum / 400 bins / 48 kHz span / -100 ... -10 dB", 20, 16, 800) ||
            !caption(*this, "Yellow: live signal   Red: peak hold 700 ms, decay 0.8 dB/update", 20, 47, 800) ||
            !caption(*this, "Synthetic data, no FFT. Tab / Enter or mouse; Ctrl+Q closes.", 20, 405, 800))
            return;

        Button *fill = button("Fill / line", 20);
        Button *peak = button("Peaks on/off", 180);
        Button *pause = button("Pause / run", 340);
        Button *clear = button("Clear", 500);
        Button *shift = button("Shift +6 kHz", 660);

        if (!fill || !peak || !pause || !clear || !shift ||
            !fill->add_event_handler<&Window::on_fill>(EventCode::Clicked, this) ||
            !peak->add_event_handler<&Window::on_peak>(EventCode::Clicked, this) ||
            !pause->add_event_handler<&Window::on_pause>(EventCode::Clicked, this) ||
            !clear->add_event_handler<&Window::on_clear>(EventCode::Clicked, this) ||
            !shift->add_event_handler<&Window::on_shift>(EventCode::Clicked, this))
            return;
        ready_ = update_layout();
    }

    bool ready() const noexcept {
        return ready_;
    }

    bool update(uint32_t now) noexcept {
        now_ = now;

        if (paused_ || (started_ && uint32_t(now - previous_) < 33))
            return true;

        const double t = now * 0.001;
        float        data[1024];

        for (unsigned i = 0; i < 1024; ++i) {
            const double x = double(i) / 1024;
            const double a = (x - 0.28 - 0.07 * std::sin(t * 0.7)) / 0.025;
            const double b = (x - 0.70 - 0.10 * std::sin(t * 0.4)) / 0.045;

            data[i] = float(-91 + 3 * std::sin(i * 1.9 + t * 7) + 66 * std::exp(-a * a) + 49 * std::exp(-b * b));
        }

        previous_ = now;
        started_ = true;
        return spectrum_->add_data(data, 1024, now);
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

    void on_fill(Event &) noexcept {
        spectrum_->set_filled(!spectrum_->filled());
    }

    void on_peak(Event &) noexcept {
        spectrum_->set_peak(!spectrum_->peak());
    }

    void on_pause(Event &) noexcept {
        paused_ = !paused_;
    }

    void on_clear(Event &) noexcept {
        spectrum_->clear_data(now_);
    }

    void on_shift(Event &) noexcept {
        spectrum_->scroll_data(6000, now_);
    }

    Spectrum *spectrum_ = nullptr;
    uint32_t  now_ = 0;
    uint32_t  previous_ = 0;
    bool      started_ = false;
    bool      paused_ = false;
    bool      ready_ = false;
};

int main(int argc, char **argv) {
    examples::SdlOptions options;

    if (!examples::parse_sdl_options(argc, argv, options))
        return 1;

    Font   font(options.font_path, 17);
    Window root(font);

    if (!font.valid() || !root.ready())
        return 1;

    const int result = examples::run_sdl(root, "Lacon / Spectrum", 840, 460, options.frame_limit, Window::tick, &root);

    if (!result)
        std::puts("spectrum SDL example: OK");
    return result;
}
