#include "common/sdl_app.hpp"
#include "widgets/button.hpp"
#include "widgets/label.hpp"
#include "font/font.hpp"
#include <cstdio>
#include <new>

using namespace lacon;
using P = StyleProperty;

class Window : public Object {
  public:
    explicit Window(const Font &font) noexcept {
        if (!set_size(800, 540) || !set_local_style(P::BgColor, Color::hex(0x101923)) ||
            !set_local_style(P::BgOpacity, 255) || !set_local_style(P::TextFont, &font) ||
            !set_local_style(P::TextColor, Color::hex(0xffffff)))
            return;

        Label *title = label(*this, "AA4 rounded rectangles / borders / clipping", 760);
        if (!title || !title->set_position(20, 14))
            return;

        const char *actions[] = { "Radius", "Opacity", "BorderPost" };
        for (unsigned i = 0; i < 3; ++i) {
            auto *button = new (std::nothrow) Button(this);
            if (!button || !button->set_size(220, 44) || !button->set_position(20 + 250 * i, 50) ||
                !decorate(*button, 10, 2, 0x2463a0) || !button->set_local_style(P::PadTop, 6) ||
                !label(*button, actions[i], 200) ||
                !button->add_event_handler(EventCode::Clicked, clicked, this))
                return;
            controls_[i] = button;
        }
        const char *captions[] = { "Square / border 4", "Radius 18 / border 4", "Pill / border 4", "Left + bottom", "Thick border", "BorderPost + child" };
        for (unsigned i = 0; i < 6; ++i) {
            cards_[i] = new (std::nothrow) Object(this);
            const int32_t radius = i == 0 ? 0 : i == 2 ? coord_max
                                                       : 18;
            if (!cards_[i] || !cards_[i]->set_size(220, 140) || !cards_[i]->set_position(20 + 250 * (i % 3), 120 + 190 * (i / 3)) ||
                !decorate(*cards_[i], radius, i == 4 ? 38 : 4, 0x24635a) ||
                !cards_[i]->set_local_style(P::PadLeft, 8) || !cards_[i]->set_local_style(P::PadTop, 12))
                return;
            Label *caption = label(*this, captions[i], 240);
            if (!caption || !caption->set_position(20 + 250 * (i % 3), 265 + 190 * (i / 3)))
                return;
        }
        if (!cards_[3]->set_local_style(P::BorderSide, int32_t(BorderSide::Left) | int32_t(BorderSide::Bottom)) ||
            !cards_[3]->set_local_style(P::BgOpacity, 70) || !cards_[5]->set_local_style(P::BorderWidth, 12) ||
            !cards_[5]->set_local_style(P::BorderPost, 1))
            return;
        auto *cover = new (std::nothrow) Object(cards_[5]);
        if (!cover || !cover->set_size(160, 60) || !cover->set_position(-20, 16) ||
            !cover->set_local_style(P::BgColor, Color::hex(0x65529c)) || !cover->set_local_style(P::BgOpacity, 255) ||
            !cover->set_local_style(P::Radius, 16))
            return;

        Label *note = label(*this, "Radius rounds the shape; child clipping remains rectangular.", 760);
        ready_ = note && note->set_position(20, 500) && update_layout();
    }

    bool ready() const noexcept {
        return ready_;
    }

  private:
    static bool decorate(Object &object, int32_t radius, int32_t width, uint32_t color) noexcept {
        return object.set_local_style(P::BgColor, Color::hex(color)) && object.set_local_style(P::BgOpacity, 255) &&
               object.set_local_style(P::Radius, radius) && object.set_local_style(P::BorderWidth, width) &&
               object.set_local_style(P::BorderColor, Color::hex(0xeda85a));
    }
    static Label *label(Object &parent, const char *text, int32_t width) noexcept {
        auto *result = new (std::nothrow) Label(&parent);
        if (!result || !result->set_text(text) || !result->set_width(width) || !result->set_height(size_content))
            return nullptr;
        return result;
    }
    static void clicked(Event &event, void *context) noexcept {
        auto &self = *static_cast<Window *>(context);
        if (event.target() == self.controls_[0]) {
            self.rounded_ = !self.rounded_;
            for (unsigned i = 0; i < 6; ++i)
                self.ready_ = self.cards_[i]->set_local_style(P::Radius, self.rounded_ ? (i == 0 ? 0 : i == 2 ? coord_max
                                                                                                              : 18)
                                                                                       : 0) &&
                              self.ready_;
        } else if (event.target() == self.controls_[1]) {
            self.translucent_ = !self.translucent_;
            for (Object *card : self.cards_)
                self.ready_ = card->set_local_style(P::BorderOpacity, self.translucent_ ? 120 : 255) && self.ready_;
        } else {
            self.post_ = !self.post_;
            self.ready_ = self.cards_[5]->set_local_style(P::BorderPost, self.post_) && self.ready_;
        }
    }
    Object *cards_[6] {};
    Button *controls_[3] {};
    bool    ready_ = false;
    bool    rounded_ = true;
    bool    translucent_ = false;
    bool    post_ = true;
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
    const int result = examples::run_sdl(root, "Lacon / Rounded rectangles", 800, 540, options.frame_limit);
    if (result || !root.ready())
        return 1;
    std::puts("rect SDL example: OK");
    return 0;
}
