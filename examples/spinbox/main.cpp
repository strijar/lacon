#include "common/sdl_app.hpp"
#include "widgets/spinbox.hpp"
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
        if (!set_size(720, 320) || !set_local_style(P::BgColor, Color::hex(0x182330)) || !set_local_style(P::BgOpacity, 255))
            return;

        if (!label(*this, "Spinbox: Left/Right = digit, Up/Down = value", 20, 15, 680))
            return;

        first_ = field(25, 85);

        auto *second = field(380, 85);

        if (!first_ || !second || !first_->set_digit_format(5, 2) || !first_->set_range(-99999, 99999) ||
            !first_->set_value(-1234) || !first_->set_step(100) ||
            !second->set_digit_format(3) || !second->set_range(0, 255) || !second->set_value(255))
            return;

        second->set_rollover(true);

        if (!label(*this, "Signed fixed decimal", 25, 145, 320) || !label(*this, "0..255 / rollover", 380, 145, 320))
            return;

        status_ = label(*this, "Click a digit. Tab changes focus. +/- changes value.", 20, 210, 680);

        if (!status_ || !button("-", 25, first_, false) || !button("+", 130, first_, true))
            return;

        ready_ = update_layout();
    }

    bool ready() const noexcept {
        return ready_;
    }

  private:
    Label *label(Object &parent, const char *text, int32_t x, int32_t y, int32_t width) noexcept {
        auto *l = new (std::nothrow) Label(&parent);

        if (!l || !l->set_font(font_) || !l->set_text(text) || !l->set_position(x, y) || !l->set_size(width, 50) || !l->set_local_style(P::TextColor, Color::hex(0xffffff)))
            return nullptr;

        return l;
    }
    Spinbox *field(int32_t x, int32_t y) noexcept {
        auto *s = new (std::nothrow) Spinbox(this);

        if (!s || !s->valid() || !s->set_font(font_) || !s->set_position(x, y) || !s->set_size(310, 50) ||
            !s->set_local_style(P::BgColor, Color::hex(0x263e55)) || !s->set_local_style(P::BgOpacity, 255) ||
            !s->set_local_style(P::TextColor, Color::hex(0xffffff)) || !s->set_local_style(P::PadLeft, 10) ||
            !s->set_local_style(P::PadTop, 10) ||
            !s->set_local_style(P::BgColor, Color::hex(0xffdb77), { Part::Cursor, State::Default }) ||
            !s->set_local_style(P::BgOpacity, 255, { Part::Cursor, State::Default }) ||
            !s->set_local_style(P::TextColor, Color::hex(0x182330), { Part::Cursor, State::Default }) ||
            !s->add_event_handler<&Window::changed>(EventCode::ValueChanged, this))
            return nullptr;

        return s;
    }

    bool button(const char *text, int32_t x, Spinbox *target, bool plus) noexcept {
        auto *b = new (std::nothrow) Button(this);

        if (!b || !b->set_position(x, 270) || !b->set_size(80, 36) || !b->set_local_style(P::BgColor, Color::hex(0x365978)) || !b->set_local_style(P::BgOpacity, 255) || !label(*b, text, 30, 2, 40))
            return false;

        return b->add_event_handler(EventCode::Clicked, plus ? increase : decrease, target);
    }

    static void increase(Event &, void *context) {
        static_cast<Spinbox *>(context)->increment();
    }

    static void decrease(Event &, void *context) {
        static_cast<Spinbox *>(context)->decrement();
    }

    void changed(Event &event) noexcept {
        if (!status_)
            return;
        auto *s = static_cast<Spinbox *>(event.target());
        char  text[120];
        std::snprintf(text, sizeof(text), "ValueChanged: value=%ld, step=%u, text=%s", long(s->value()), unsigned(s->step()), s->text());
        if (!status_->set_text(text))
            ready_ = false;
    }

    Font    &font_;
    Spinbox *first_ = nullptr;
    Label   *status_ = nullptr;
    bool     ready_ = false;
};

int main(int argc, char **argv) {
    examples::SdlOptions options;

    if (!examples::parse_sdl_options(argc, argv, options))
        return 1;

    Font font(options.font_path, 20);

    if (!font.valid())
        return 1;

    Window root(font);

    if (!root.ready())
        return 1;

    const int result = examples::run_sdl(root, "Lacon Spinbox", 720, 320, options.frame_limit);

    if (!result)
        std::puts("spinbox SDL example: OK");

    return result;
}
