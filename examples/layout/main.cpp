#include "common/sdl_app.hpp"
#include "widgets/button.hpp"
#include "widgets/label.hpp"
#include "font/font.hpp"

#include <cstdio>
#include <new>

using namespace lacon;
using P = StyleProperty;

static bool background(Object &object, uint32_t color) noexcept {
    return object.set_local_style(P::BgColor, Color::hex(color)) && object.set_local_style(P::BgOpacity, 255);
}

class Window : public Object {
  public:
    explicit Window(const Font &font) noexcept {
        if (!set_size(800, 520) || !set_flex_flow(FlexFlow::Column) ||
            !set_local_style(P::TextFont, &font) || !set_local_style(P::TextColor, Color::hex(0xffffff)) ||
            !background(*this, 0x101923) || !padding(*this, 20) || !set_local_style(P::PadRow, 12) ||
            !make_label(*this, "Layout / Flex - try Resize, Reverse and Hide/show"))
            return;

        Object *controls = make_row(*this, FlexFlow::Row);
        Button *resize = controls ? make_button(*controls, "Resize", 170) : nullptr;
        Button *reverse = controls ? make_button(*controls, "Reverse", 170) : nullptr;
        Button *hide = controls ? make_button(*controls, "Hide/show Two", 170) : nullptr;

        panel_ = new (std::nothrow) Object(this);

        if (!resize || !reverse || !hide || !panel_ ||
            !resize->add_event_handler<&Window::on_resize>(EventCode::Clicked, this) ||
            !reverse->add_event_handler<&Window::on_reverse>(EventCode::Clicked, this) ||
            !hide->add_event_handler<&Window::on_hide>(EventCode::Clicked, this) ||
            !panel_->set_width(percent(100)) || !panel_->set_height(size_content) ||
            !panel_->set_flex_flow(FlexFlow::Column) || !padding(*panel_, 12) ||
            !panel_->set_local_style(P::PadRow, 12) || !background(*panel_, 0x1e2b3b) ||
            !make_label(*panel_, "Fixed 100 / grow 1 (max 180) / grow 2"))
            return;

        Object *grow = make_row(*panel_, FlexFlow::Row);
        Button *fixed = grow ? make_button(*grow, "100 px", 100) : nullptr;
        Button *small = grow ? make_button(*grow, "grow 1", 0) : nullptr;
        Button *large = grow ? make_button(*grow, "grow 2", 0) : nullptr;

        if (!fixed || !small || !large || !small->set_flex_grow(1) || !large->set_flex_grow(2) ||
            !small->set_local_style(P::MinWidth, 80) || !small->set_local_style(P::MaxWidth, 180) ||
            !background(*small, 0x16765c) || !background(*large, 0x65529c) ||
            !make_label(*panel_, "Wrap + content height (buttons are 130 px)"))
            return;

        fixed->set_clickable(false);
        small->set_clickable(false);
        large->set_clickable(false);

        wrap_ = make_row(*panel_, FlexFlow::RowWrap);

        if (!wrap_ || !make_button(*wrap_, "One", 130))
            return;

        second_ = make_button(*wrap_, "Two", 130);
        ready_ = second_ && make_button(*wrap_, "Three", 130) && make_button(*wrap_, "Four", 130) && update_layout();
    }

    bool ready() const noexcept {
        return ready_;
    }

  private:
    static bool padding(Object &object, int32_t value) noexcept {
        return object.set_local_style(P::PadLeft, value) && object.set_local_style(P::PadRight, value) &&
               object.set_local_style(P::PadTop, value) && object.set_local_style(P::PadBottom, value);
    }

    static Label *make_label(Object &parent, const char *text) noexcept {
        auto *label = new (std::nothrow) Label(&parent);

        if (!label || !label->set_text(text) || !label->set_width(percent(100)) || !label->set_height(size_content))
            return nullptr;
        return label;
    }

    static Object *make_row(Object &parent, FlexFlow flow) noexcept {
        auto *row = new (std::nothrow) Object(&parent);

        if (!row || !row->set_width(percent(100)) || !row->set_height(size_content) || !row->set_flex_flow(flow) ||
            !row->set_local_style(P::PadColumn, 10) || !row->set_local_style(P::PadRow, 10))
            return nullptr;
        return row;
    }

    static Button *make_button(Object &parent, const char *text, int32_t width) noexcept {
        auto *button = new (std::nothrow) Button(&parent);

        if (!button || !button->set_size(width, 44) || !background(*button, 0x2463a0) ||
            !button->set_local_style(P::BgColor, Color::hex(0x169b77), { Part::Main, State::Pressed }) ||
            !button->set_local_style(P::PadLeft, 8) || !button->set_local_style(P::PadRight, 8) ||
            !button->set_local_style(P::PadTop, 10))
            return nullptr;

        Label *label = make_label(*button, text);

        if (!label || !label->set_local_style(P::TextAlign, int32_t(TextAlign::Center)))
            return nullptr;
        return button;
    }

    void on_resize(Event &) noexcept {
        narrow_ = !narrow_;
        ready_ = ready_ && panel_->set_width(narrow_ ? 420 : percent(100));
    }

    void on_reverse(Event &) noexcept {
        reverse_ = !reverse_;
        ready_ = ready_ && wrap_->set_flex_flow(reverse_ ? FlexFlow::RowWrapReverse : FlexFlow::RowWrap);
    }

    void on_hide(Event &) noexcept {
        second_->set_hidden(!second_->hidden());
    }

    Object *panel_ = nullptr;
    Object *wrap_ = nullptr;
    Button *second_ = nullptr;
    bool    ready_ = false;
    bool    narrow_ = false;
    bool    reverse_ = false;
};

int main(int argc, char **argv) {
    examples::SdlOptions options;

    if (!examples::parse_sdl_options(argc, argv, options))
        return 1;

    Font font(options.font_path, 18);

    if (!font.valid()) {
        std::fprintf(stderr, "Cannot load font: %s\n", options.font_path);
        return 1;
    }

    Window root(font);

    if (!root.ready()) {
        std::fprintf(stderr, "Cannot initialize Layout example; check the font path\n");
        return 1;
    }

    const int result = examples::run_sdl(root, "Lacon / Layout + Flex", 800, 520, options.frame_limit);

    if (result || !root.ready())
        return 1;

    std::puts("layout SDL example: OK");
    return 0;
}
