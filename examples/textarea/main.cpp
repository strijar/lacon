#include "common/sdl_app.hpp"
#include "widgets/textarea.hpp"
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
        if (!set_size(720, 360) || !set_local_style(P::BgColor, Color::hex(0x182330)) ||
            !set_local_style(P::BgOpacity, 255))
            return;
        if (!label("Textarea: UTF-8 / click / arrows / Home / End", 20, 18, 680))
            return;
        first_ = field("Hello, мир!", 20, 80, 430);
        if (!first_ || !field("Long text: move to Home, End or click inside this field", 20, 145, 430))
            return;

        auto *disabled = field("Disabled", 475, 80, 220);

        if (!disabled)
            return;
        disabled->set_state(State::Disabled);
        status_ = label("Type text. Enter sends Ready; Tab changes focus.", 20, 215, 680);
        if (!status_)
            return;

        auto *reset = new (std::nothrow) Button(this);

        if (!reset || !reset->set_position(20, 290) || !reset->set_size(240, 44) ||
            !reset->set_local_style(P::BgColor, Color::hex(0x365978)) || !reset->set_local_style(P::BgOpacity, 255) ||
            !reset->add_event_handler<&Window::reset>(EventCode::Clicked, this))
            return;

        auto *caption = new (std::nothrow) Label(reset);

        if (!caption || !caption->set_font(font_) || !caption->set_text("Reset first field") ||
            !caption->set_size(220, 30) || !caption->set_position(10, 7) ||
            !caption->set_local_style(P::TextColor, Color::hex(0xffffff)))
            return;
        ready_ = update_layout();
    }

    bool ready() const noexcept {
        return ready_;
    }

  private:
    Label *label(const char *text, int32_t x, int32_t y, int32_t width) noexcept {
        auto *label = new (std::nothrow) Label(this);

        if (!label || !label->set_font(font_) || !label->set_text(text) ||
            !label->set_position(x, y) || !label->set_size(width, 60) ||
            !label->set_local_style(P::TextColor, Color::hex(0xffffff)))
            return nullptr;

        return label;
    }
    Textarea *field(const char *text, int32_t x, int32_t y, int32_t width) noexcept {
        auto *field = new (std::nothrow) Textarea(this);

        if (!field || !field->set_font(font_) || !field->set_text(text) ||
            !field->set_position(x, y) || !field->set_size(width, 46) ||
            !field->set_local_style(P::BgColor, Color::hex(0x263e55)) ||
            !field->set_local_style(P::BgOpacity, 255) ||
            !field->set_local_style(P::TextColor, Color::hex(0xffffff)) ||
            !field->set_local_style(P::PadLeft, 10) || !field->set_local_style(P::PadRight, 10) ||
            !field->set_local_style(P::PadTop, 8) || !field->set_local_style(P::PadBottom, 8) ||
            !field->set_local_style(P::BorderWidth, 1) ||
            !field->set_local_style(P::BorderOpacity, 255) ||
            !field->set_local_style(P::BorderColor, Color::hex(0x6488a7)) ||
            !field->set_local_style(P::Opacity, 100, { Part::Main, State::Disabled }) ||
            !field->set_local_style(P::Width, 2, { Part::Cursor, State::Default }) ||
            !field->set_local_style(P::BgColor, Color::hex(0xffdb77), { Part::Cursor, State::Default }) ||
            !field->set_local_style(P::BgOpacity, 255, { Part::Cursor, State::Default }) ||
            !field->add_event_handler<&Window::changed>(EventCode::ValueChanged, this) ||
            !field->add_event_handler<&Window::submitted>(EventCode::Ready, this))
            return nullptr;

        return field;
    }

    void changed(Event &event) noexcept {
        auto *field = static_cast<Textarea *>(event.target());
        char  text[200];

        std::snprintf(text, sizeof(text), "ValueChanged: %u | characters: %u | cursor: %u", ++changes_, field->length(), field->cursor_position());
        if (status_ && !status_->set_text(text))
            ready_ = false;
    }

    void submitted(Event &event) noexcept {
        auto *field = static_cast<Textarea *>(event.target());

        if (!status_->set_text(field->text()))
            ready_ = false;
    }

    void reset(Event &) noexcept {
        first_->set_text("Hello, мир!");
    }

    Font     &font_;
    Textarea *first_ = nullptr;
    Label    *status_ = nullptr;
    unsigned  changes_ = 0;
    bool      ready_ = false;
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

    const int result = examples::run_sdl(root, "Lacon Textarea", 720, 360, options.frame_limit);
    if (!result)
        std::puts("textarea SDL example: OK");
    return result;
}
