#include "draw/draw.hpp"
#include "icon_png.hpp"
#include "common/sdl_app.hpp"
#include "drivers/sdl_keyboard_input.hpp"
#include "draw/png.hpp"
#include "widgets/image.hpp"
#include "widgets/button.hpp"
#include "widgets/label.hpp"
#include "drivers/sdl_pointer_input.hpp"
#include "drivers/sdl_event_loop.hpp"
#include "drivers/sdl_window.hpp"
#include "display/display.hpp"

#include <SDL.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

using namespace lacon;

class Window : public Object {
  public:
    Window(const Font &font, const DrawBuffer &icon) noexcept {
        set_clickable(false);
        ready_ = set_size(640, 240) && set_local_style(StyleProperty::TextFont, &font) &&
                 set_local_style(StyleProperty::TextColor, Color::hex(0xffffff)) &&
                 set_local_style(StyleProperty::BgColor, Color::hex(0x101923)) &&
                 set_local_style(StyleProperty::BgOpacity, 255);
        button_ = make_button(32, "Click", &icon);

        Button *reset = make_button(224, "Reset");
        Button *disabled = make_button(416, "Disabled");
        message_ = new (std::nothrow) Label(this);
        ready_ = ready_ && button_ && reset && disabled && message_ &&
                 message_->set_position(32, 20) && message_->set_size(576, 40) &&
                 message_->set_text(u8"Нажмите кнопку — Lacon / SDL") &&
                 button_->add_event_handler<&Window::on_click>(EventCode::Clicked, this) &&
                 reset->add_event_handler<&Window::on_reset>(EventCode::Clicked, this) &&
                 disabled->set_state(State::Disabled);
    }

    bool ready() const noexcept {
        return ready_;
    }

    bool callbacks_ok() const noexcept {
        return callbacks_ok_;
    }

  private:
    Button *make_button(int32_t x, const char *text, const DrawBuffer *icon = nullptr) noexcept {
        auto *button = new (std::nothrow) Button(this);

        if (!button)
            return nullptr;

        auto *label = new (std::nothrow) Label(button);

        if (!label || !button->set_position(x, 88) || !button->set_size(160, 56) ||
            !button->set_local_style(StyleProperty::BgOpacity, 255) ||
            !button->set_local_style(StyleProperty::BgColor, Color::hex(0x2463a0)) ||
            !button->set_local_style(StyleProperty::BgColor, Color::hex(0x169b77), { Part::Main, State::Pressed }) ||
            !button->set_local_style(StyleProperty::BgColor, Color::hex(0x45505c), { Part::Main, State::Disabled }) ||
            !label->set_position(icon ? 44 : 8, 10) || !label->set_size(icon ? 108 : 144, 36) ||
            !label->set_local_style(StyleProperty::TextAlign, int32_t(TextAlign::Center)) ||
            !label->set_text(text))
            return nullptr;

        if (icon) {
            auto *image = new (std::nothrow) Image(button);

            if (!image || !image->set_position(12, 16) || !image->set_size(24, 24) || !image->set_source(icon))
                return nullptr;

            // Image is nonclickable: pointer events still target the Button.
        }

        return button;
    }

    void on_click(Event &) {
        char text[80];

        ++clicks_;
        std::snprintf(text, sizeof(text), "Clicked: %u", clicks_);
        callbacks_ok_ = callbacks_ok_ && message_->set_text(text);
    }

    void on_reset(Event &) {
        clicks_ = 0;
        callbacks_ok_ = callbacks_ok_ && message_->set_text("Counter reset");
    }

    Button  *button_ = nullptr;
    Label   *message_ = nullptr;
    unsigned clicks_ = 0;
    bool     ready_ = false;
    bool     callbacks_ok_ = true;
};

static int run(const Font &font, const DrawBuffer &icon, unsigned frame_limit) {
    Window     root(font, icon);
    DrawBuffer buffer;

    if (!root.ready() || !buffer.allocate(640, 240, render_target_format()))
        return 1;

    SdlWindow window("Lacon — Button / pointer input", 640, 240);

    if (!window.valid())
        return 1;

    Display display(root, buffer, window);
    Group   group;

    if (!examples::setup_keyboard(group, root))
        return 1;
    SdlKeyboardInput keyboard(group);
    group.focus_next();
    SdlPointerInput input(display);
    SdlEventLoop    sdl_events(window, &input, &keyboard); // Borrows window/input; destroyed first.

    if (!display.valid() || !input.valid() || !sdl_events.valid())
        return 1;

    unsigned frames = 0;

    // Library code reads SDL mouse events and dispatches Object events.
    // Application code only connects the device and refreshes the display.
    EventLoop &events = sdl_events;

    while (events.poll()) {
        if (!display.refresh() || !window.present() || !root.callbacks_ok())
            return 1;
        ++frames;

        if (frame_limit && frames >= frame_limit)
            break;
        SDL_Delay(16);
    }

    std::puts("button example: OK");
    return 0;
}

int main(int argc, char **argv) {
    unsigned frame_limit = 0;

    if (argc != 2) {
        char      *end = nullptr;
        const long count = argc == 4 ? std::strtol(argv[3], &end, 10) : 0;

        if (argc != 4 || std::strcmp(argv[2], "--frames") != 0 || !end || *end || count < 1 || count > 1000000) {
            std::fprintf(stderr, "Usage: %s FONT.ttf [--frames 1..1000000]\n", argv[0]);
            return 1;
        }
        frame_limit = unsigned(count);
    }

    Font font(argv[1], 24);

    if (!font.valid())
        return 1;

    // Decode once. The entire Window tree is destroyed before the buffer is freed.
    DrawBuffer *icon = decode_png(button_icon_png, sizeof(button_icon_png) - 1);

    if (!icon)
        return 1;

    const int result = run(font, *icon, frame_limit);

    delete icon;
    return result;
}
