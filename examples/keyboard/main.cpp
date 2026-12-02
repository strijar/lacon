#include "common/sdl_app.hpp"
#include "widgets/keyboard.hpp"
#include "widgets/textarea.hpp"
#include "widgets/label.hpp"
#include <new>
#include <cstdio>

using namespace lacon;
using P = StyleProperty;
using A = KeyboardAction;
using M = KeyboardMode;

// A custom layout coexists with all four built-in maps; captions are not commands.
static bool russian(KeyboardMap &map) noexcept {
    const char *rows[][12] = {
        {"й",  "ц", "у", "к", "е", "н", "г", "ш", "щ", "з", "х",    "ъ"   },
        { "ф", "ы", "в", "а", "п", "р", "о", "л", "д", "ж", "э",    nullptr},
        { "я", "ч", "с", "м", "и", "т", "ь", "б", "ю", "ё", nullptr, nullptr}
    };

    for (unsigned row = 0; row < 3; ++row) {
        for (const char *letter : rows[row]) {
            if (letter && !map.add_key(letter))
                return false;
        }

        if (!map.new_row())
            return false;
    }

    return map.add_key("EN", 2, A::ChangeMode, M::TextLower) &&
           map.add_key("1#", 2, A::ChangeMode, M::Special) &&
           map.add_key("Left", 2, A::Left) && map.add_key(" ", 6) &&
           map.add_key("Right", 2, A::Right) && map.add_key("Back", 3, A::Backspace) &&
           map.add_key("Enter", 3, A::Enter) && map.add_key("OK", 2, A::Ready);
}

class Window : public Object {
  public:
    explicit Window(Font &font) noexcept
        : font_(font) {
        if (!set_size(960, 560) || !set_local_style(P::BgColor, Color::hex(0x182330)) || !set_local_style(P::BgOpacity, 255))
            return;

        keyboard_ = new (std::nothrow) Keyboard(this);
        first_ = field(20, 45, 440, 48, "One line / одна строка", true);

        auto *second = field(480, 45, 460, 105, "Multiline\nНесколько строк", false);

        status_ = label(*this, "Click a field, then type. Lang switches EN / RU; 1# opens punctuation.", 20, 170, 920, 35);

        if (!keyboard_ || !first_ || !second || !status_ || !keyboard_->set_font(font_) ||
            !keyboard_->set_position(20, 225) || !keyboard_->set_size(920, 315))
            return;

        const StyleSelector items = { Part::Items, State::Default };

        if (!keyboard_->set_local_style(P::PadRow, 6) || !keyboard_->set_local_style(P::PadColumn, 5) ||
            !keyboard_->set_local_style(P::BgOpacity, 255, items) || !keyboard_->set_local_style(P::BgColor, Color::hex(0x29455c), items) ||
            !keyboard_->set_local_style(P::TextColor, Color::hex(0xffffff), items) || !keyboard_->set_local_style(P::Radius, 5, items) ||
            !keyboard_->set_local_style(P::BgColor, Color::hex(0x4c627c), { Part::Items, State::Checked }) ||
            !keyboard_->set_local_style(P::BgColor, Color::hex(0x97752f), { Part::Items, State::FocusKey }) ||
            !keyboard_->set_local_style(P::BgColor, Color::hex(0x4c96b5), { Part::Items, State::Pressed }) ||
            !keyboard_->add_event_handler<&Window::on_ready>(EventCode::Ready, this) ||
            !keyboard_->add_event_handler<&Window::cancel>(EventCode::Cancel, this))
            return;

        KeyboardMap map;

        if (!russian(map) || !keyboard_->set_map(M::User1, map) || !mode_button("123", 20, M::Number) ||
            !mode_button("EN", 140, M::TextLower) || !mode_button("RU", 260, M::User1))
            return;
        keyboard_->set_textarea(first_);
        keyboard_->move_before(nullptr); // Keep the first editor first in the focus group.
        ready_ = update_layout();
    }

    bool ready() const noexcept {
        return ready_;
    }

  private:
    Label *label(Object &parent, const char *text, int32_t x, int32_t y, int32_t width, int32_t height) noexcept {
        auto *l = new (std::nothrow) Label(&parent);

        if (!l || !l->set_font(font_) || !l->set_text(text) || !l->set_position(x, y) || !l->set_size(width, height) ||
            !l->set_local_style(P::TextColor, Color::hex(0xffffff)))
            return nullptr;
        return l;
    }

    Textarea *field(int32_t x, int32_t y, int32_t w, int32_t h, const char *text, bool one_line) noexcept {
        auto *ta = new (std::nothrow) Textarea(this);

        if (!ta || !ta->set_font(font_) || !ta->set_one_line(one_line) || !ta->set_text(text) || !ta->set_position(x, y) || !ta->set_size(w, h) ||
            !ta->set_local_style(P::BgColor, Color::hex(0x263e55)) || !ta->set_local_style(P::BgOpacity, 255) ||
            !ta->set_local_style(P::TextColor, Color::hex(0xffffff)) || !ta->set_local_style(P::PadLeft, 8) || !ta->set_local_style(P::PadTop, 8) ||
            !ta->set_local_style(P::BgColor, Color::hex(0xffd777), { Part::Cursor, State::Default }) ||
            !ta->set_local_style(P::BgOpacity, 255, { Part::Cursor, State::Default }) ||
            !ta->set_local_style(P::TextColor, Color::hex(0x182330), { Part::Cursor, State::Default }) ||
            !ta->add_event_handler<&Window::focus>(EventCode::Focused, this) || !ta->add_event_handler<&Window::entered>(EventCode::Ready, this))
            return nullptr;
        return ta;
    }

    bool mode_button(const char *text, int32_t x, M mode) noexcept {
        // Mode selectors keep the editing field in the focus group.
        auto *button = new (std::nothrow) Object(this);

        if (!button || !button->set_position(x, 108) || !button->set_size(105, 42) ||
            !button->set_local_style(P::BgColor, Color::hex(0x365978)) || !button->set_local_style(P::BgOpacity, 255) ||
            !label(*button, text, 30, 7, 70, 30))
            return false;
        if (mode == M::Number)
            return button->add_event_handler<&Window::numbers>(EventCode::Clicked, this);
        if (mode == M::User1)
            return button->add_event_handler<&Window::ru>(EventCode::Clicked, this);
        return button->add_event_handler<&Window::en>(EventCode::Clicked, this);
    }

    void focus(Event &event) noexcept {
        keyboard_->set_textarea(static_cast<Textarea *>(event.target()));
    }
    void numbers(Event &) noexcept {
        keyboard_->set_mode(M::Number);
    }
    void ru(Event &) noexcept {
        keyboard_->set_mode(M::User1);
    }
    void en(Event &) noexcept {
        keyboard_->set_mode(M::TextLower);
    }
    void on_ready(Event &) noexcept {
        status_->set_text("Keyboard Ready; target receives Ready too. No automatic hiding.");
    }
    void entered(Event &) noexcept {
        status_->set_text("Textarea Ready: one-line Enter or keyboard OK.");
    }
    void cancel(Event &) noexcept {
        status_->set_text("Cancel: application decides whether to hide the keyboard.");
    }

    Font     &font_;
    Keyboard *keyboard_ = nullptr;
    Textarea *first_ = nullptr;
    Label    *status_ = nullptr;
    bool      ready_ = false;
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

    const int result = examples::run_sdl(root, "Lacon Keyboard: English / Russian / numbers", 960, 560, options.frame_limit);

    if (!result)
        std::puts("keyboard SDL example: OK");
    return result;
}
