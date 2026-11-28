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

static Label *label(Object &parent, const char *text) noexcept {
    auto *result = new (std::nothrow) Label(&parent);

    if (!result || !result->set_text(text) || !result->set_width(percent(100)) || !result->set_height(size_content))
        return nullptr;
    return result;
}

static Button *button(Object &parent, const char *text, int32_t width = 160) noexcept {
    auto *result = new (std::nothrow) Button(&parent);

    if (!result || !result->set_size(width, 44) || !background(*result, 0x2463a0) ||
        !result->set_local_style(P::BgColor, Color::hex(0x169b77), { Part::Main, State::Pressed }) ||
        !result->set_local_style(P::PadTop, 10) || !result->set_local_style(P::PadLeft, 10) ||
        !result->set_local_style(P::PadRight, 10) || !label(*result, text))
        return nullptr;
    return result;
}

static bool container(Object &object, ScrollDirection direction, FlexFlow flow) noexcept {
    return object.set_scroll_direction(direction) && object.set_flex_flow(flow) &&
           background(object, 0x1e2b3b) && object.set_local_style(P::PadLeft, 12) &&
           object.set_local_style(P::PadRight, 12) && object.set_local_style(P::PadTop, 12) &&
           object.set_local_style(P::PadBottom, 12) && object.set_local_style(P::PadRow, 10) &&
           object.set_local_style(P::PadColumn, 10) &&
           object.set_local_style(P::Width, 4, { Part::Scrollbar }) &&
           object.set_local_style(P::BgColor, Color::hex(0x8fb2cf), { Part::Scrollbar }) &&
           object.set_local_style(P::BgOpacity, 220, { Part::Scrollbar }) &&
           object.set_local_style(P::PadRight, 3, { Part::Scrollbar }) &&
           object.set_local_style(P::PadBottom, 3, { Part::Scrollbar });
}

class Window : public Object {
  public:
    explicit Window(const Font &font) noexcept {
        if (!set_size(800, 560) || !background(*this, 0x101923) ||
            !set_local_style(P::TextFont, &font) || !set_local_style(P::TextColor, Color::hex(0xffffff)))
            return;
        Label  *title = label(*this, "Scroll: wheel or drag. Drag the cards horizontally; the list vertically.");
        Button *home = button(*this, "Home");
        Button *end = button(*this, "End");
        Button *resize = button(*this, "Resize");
        Button *remove = button(*this, "Remove last");

        status_ = label(*this, "");
        panel_ = new (std::nothrow) Object(this);
        if (!title || !home || !end || !resize || !remove || !status_ || !panel_ ||
            !title->set_position(20, 12) || !home->set_position(20, 44) || !end->set_position(190, 44) ||
            !resize->set_position(360, 44) || !remove->set_position(530, 44) || !status_->set_position(20, 94) ||
            !home->add_event_handler<&Window::home>(EventCode::Clicked, this) ||
            !end->add_event_handler<&Window::end>(EventCode::Clicked, this) ||
            !resize->add_event_handler<&Window::resize>(EventCode::Clicked, this) ||
            !remove->add_event_handler<&Window::remove>(EventCode::Clicked, this) ||
            !panel_->set_position(20, 130) || !panel_->set_size(760, 410) ||
            !container(*panel_, ScrollDirection::Vertical, FlexFlow::Column) ||
            !panel_->add_event_handler<&Window::changed>(EventCode::Scroll, this))
            return;

        cards_ = new (std::nothrow) Object(panel_);
        if (!cards_ || !cards_->set_width(percent(100)) || !cards_->set_height(94) ||
            !container(*cards_, ScrollDirection::Horizontal, FlexFlow::Row) || !background(*cards_, 0x34334d) ||
            !cards_->add_event_handler<&Window::changed>(EventCode::Scroll, this))
            return;
        for (unsigned i = 0; i < 6; ++i) {
            char text[32];

            std::snprintf(text, sizeof(text), "Card %u", i + 1);

            Button *item = button(*cards_, text, 180);

            if (!item || !item->set_height(64) || !item->add_event_handler<&Window::clicked>(EventCode::Clicked, this))
                return;
        }

        for (unsigned i = 0; i < 12; ++i) {
            char text[48];

            std::snprintf(text, sizeof(text), "Row %u - click or drag", i + 1);

            Button *item = button(*panel_, text);

            if (!item || !item->set_width(percent(100)) || !item->add_event_handler<&Window::clicked>(EventCode::Clicked, this))
                return;
        }
        ready_ = update_layout() && update_status();
    }

    bool ready() const noexcept {
        return ready_;
    }

  private:
    bool update_status() noexcept {
        char text[100];

        std::snprintf(text, sizeof(text), "Vertical: %d / %d   Cards: %d   Clicks: %u", panel_->scroll_y(), panel_->scroll_extent().height, cards_->scroll_x(), clicks_);
        return status_->set_text(text);
    }

    void home(Event &) noexcept {
        ready_ = panel_->scroll_to(0, 0) && cards_->scroll_to(0, 0) && update_status();
    }

    void end(Event &) noexcept {
        ready_ = panel_->scroll_to(0, coord_max) && update_status();
    }

    void resize(Event &) noexcept {
        narrow_ = !narrow_;
        ready_ = panel_->set_size(narrow_ ? 580 : 760, narrow_ ? 300 : 410) && update_layout() && update_status();
    }

    void remove(Event &) noexcept {
        if (panel_->last_child() != cards_)
            delete panel_->last_child();
        ready_ = update_layout() && update_status();
    }

    void changed(Event &) noexcept {
        ready_ = update_status();
    }

    void clicked(Event &) noexcept {
        ++clicks_;
        ready_ = update_status();
    }

    Label   *status_ = nullptr;
    Object  *panel_ = nullptr;
    Object  *cards_ = nullptr;
    unsigned clicks_ = 0;
    bool     narrow_ = false;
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

    if (!root.ready()) {
        std::fputs("Cannot initialize Scroll example\n", stderr);
        return 1;
    }

    const int result = examples::run_sdl(root, "Lacon / Scrolling", 800, 560, options.frame_limit);
    if (result || !root.ready())
        return 1;

    std::puts("scroll SDL example: OK");
    return 0;
}
