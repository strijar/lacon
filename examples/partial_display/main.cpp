#include "draw/draw.hpp"
#include "common/sdl_app.hpp"
#include "../bitmap_font/demo_font.hpp"
#include "display/display.hpp"
#include "drivers/sdl_window.hpp"
#include "widgets/button.hpp"
#include "widgets/label.hpp"

#include <cstdio>
#include <new>

using namespace lacon;
using P = StyleProperty;

class Window : public Object {
  public:
    explicit Window(Font &font) noexcept
        : font_(font) {
        if (!set_size(840, 460) || !set_local_style(P::BgColor, Color::hex(0x182330)) || !set_local_style(P::BgOpacity, 255))
            return;

        if (!label(*this, "Partial Display: 840 x 460 screen", 24, 20, 790, 40) ||
            !label(*this, "Buffer: 280 x 39 pixels = 13 screen rows", 24, 65, 790, 40) ||
            !label(*this, "AVATAR   To Wa   0123456789   23\xc2\xb0", 24, 125, 790, 40) ||
            !label(*this, "Icons:  \xef\x80\x81  \xef\x80\x93  \xef\x80\x8c  \xef\x81\x8b  \xef\x81\x8c  \xef\x83\xb3", 24, 175, 790, 40))
            return;

        sample_ = label(*this, "Text and opacity cross strip boundaries. Click to redraw only damaged areas.", 24, 235, 590, 106);

        if (!sample_ || !sample_->set_local_style(P::BgColor, Color::hex(0x293c50)) ||
            !sample_->set_local_style(P::BgOpacity, 255) || !sample_->set_local_style(P::PadLeft, 12) ||
            !sample_->set_local_style(P::PadTop, 8) || !sample_->set_local_style(P::PadRight, 12))
            return;

        auto *button = new (std::nothrow) Button(this);

        if (!button || !button->set_position(24, 380) || !button->set_size(370, 50) ||
            !button->set_local_style(P::BgColor, Color::hex(0x365978)) || !button->set_local_style(P::BgOpacity, 255) ||
            !button->add_event_handler<&Window::clicked>(EventCode::Clicked, this) ||
            !label(*button, "Toggle text opacity", 12, 8, 346, 36))
            return;

        ok_ = update_layout();
    }

    bool valid() const noexcept {
        return ok_;
    }

  private:
    Label *label(Object &parent, const char *text, int32_t x, int32_t y, int32_t width, int32_t height) noexcept {
        auto *result = new (std::nothrow) Label(&parent);

        if (!result || !result->set_font(font_) || !result->set_text(text) || !result->set_position(x, y) ||
            !result->set_size(width, height) || !result->set_local_style(P::TextColor, Color::hex(0xf1f5f9)))
            return nullptr;

        return result;
    }

    void clicked(Event &) noexcept {
        dimmed_ = !dimmed_;
        ok_ = ok_ && sample_->set_local_style(P::TextOpacity, dimmed_ ? 100 : 255);
    }

    Font  &font_;
    Label *sample_ = nullptr;
    bool   dimmed_ = false;
    bool   ok_ = false;
};

static bool update(void *context, uint32_t) noexcept {
    return static_cast<Window *>(context)->valid();
}

int main(int argc, char **argv) {
    examples::SdlOptions options;

    if (!examples::parse_sdl_options(argc, argv, options, false))
        return 1;

    Font font(demo_font_data);

    if (!font.valid())
        return 1;

    Window root(font);

    if (!root.valid())
        return 1;

    DrawBuffer buffer;

    if (!buffer.allocate(280, 39, render_target_format()))
        return 1;

    SdlWindow window("Lacon / Partial Display", 840, 460);
    Display   display(root, buffer, window, Size { 840, 460 });

    const int result = examples::run_sdl(root, display, window, options.frame_limit, update, &root);

    if (!result)
        std::puts("partial display SDL example: OK");

    return result;
}
