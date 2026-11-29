#include "common/sdl_app.hpp"
#include "widgets/dropdown.hpp"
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
        if (!set_size(720, 480) || !set_local_style(P::BgColor, Color::hex(0x182330)) ||
            !set_local_style(P::BgOpacity, 255))
            return;

        if (!label(*this, "Dropdown: Tab / arrows / Enter / Escape", 24, 16, 670))
            return;

        auto *panel = new (std::nothrow) Object(this);

        if (!panel || !panel->set_position(24, 70) || !panel->set_size(300, 90) ||
            !panel->set_local_style(P::BgColor, Color::hex(0x263649)) || !panel->set_local_style(P::BgOpacity, 255))
            return;

        first_ = new (std::nothrow) Dropdown(panel);
        second_ = new (std::nothrow) Dropdown(this);

        if (!first_ || !second_ || !decorate(*first_) || !decorate(*second_) ||
            !first_->set_position(16, 20) || !second_->set_position(380, 395) ||
            !first_->set_options("English\nРусский\nDeutsch\nFrançais\nEspañol\nItaliano\nPortuguês\nPolski\nČeština\nSuomi\nSvenska\nDansk\nNorsk\nEesti") ||
            !second_->set_options("Automatic\nLow\nMedium\nHigh\nMaximum") ||
            !second_->set_selected(2))
            return;

        status_ = label(*this, "ValueChanged: 0", 380, 80, 320);

        if (!status_ || !label(*this, "List escapes the small panel.", 380, 130, 320) ||
            !label(*this, "Wheel / drag scroll the list.", 380, 170, 320) ||
            !label(*this, "Bottom list opens upward.", 380, 350, 320))
            return;

        auto *reset = new (std::nothrow) Button(this);

        if (!reset || !reset->set_position(380, 230) || !reset->set_size(270, 42) ||
            !reset->set_local_style(P::BgColor, Color::hex(0x365978)) || !reset->set_local_style(P::BgOpacity, 255) ||
            !reset->add_event_handler<&Window::reset>(EventCode::Clicked, this) ||
            !label(*reset, "Reset first (no event)", 10, 6, 250))
            return;
        ready_ = update_layout() && first_->open();
    }

    bool ready() const noexcept {
        return ready_;
    }

  private:
    Label *label(Object &parent, const char *text, int32_t x, int32_t y, int32_t width) noexcept {
        auto *result = new (std::nothrow) Label(&parent);

        if (!result || !result->set_font(font_) || !result->set_text(text) ||
            !result->set_position(x, y) || !result->set_size(width, 60) ||
            !result->set_local_style(P::TextColor, Color::hex(0xffffff)))
            return nullptr;

        return result;
    }

    bool decorate(Dropdown &dropdown) noexcept {
        if (!dropdown.set_font(font_) || !dropdown.set_size(270, 44) ||
            !dropdown.set_local_style(P::BgColor, Color::hex(0x365978)) ||
            !dropdown.set_local_style(P::BgOpacity, 255) ||
            !dropdown.set_local_style(P::TextColor, Color::hex(0xffffff)) ||
            !dropdown.set_local_style(P::PadLeft, 10) || !dropdown.set_local_style(P::PadRight, 10) ||
            !dropdown.add_event_handler<&Window::changed>(EventCode::ValueChanged, this))
            return false;

        Object *list = dropdown.list();

        if (!list)
            return false;

        return list->set_local_style(P::BgColor, Color::hex(0x263e55)) &&
               list->set_local_style(P::BgOpacity, 255) &&
               list->set_local_style(P::TextColor, Color::hex(0xe4edf5)) &&
               list->set_local_style(P::TextLineSpace, 8) &&
               list->set_local_style(P::PadLeft, 10) && list->set_local_style(P::PadRight, 10) &&
               list->set_local_style(P::PadTop, 6) && list->set_local_style(P::PadBottom, 6) &&
               list->set_local_style(P::BorderWidth, 1) &&
               list->set_local_style(P::BorderColor, Color::hex(0x698aa8)) &&
               list->set_local_style(P::BorderOpacity, 255) &&
               list->set_local_style(P::BgColor, Color::hex(0x1b897a), { Part::Selected, State::Default }) &&
               list->set_local_style(P::BgOpacity, 255, { Part::Selected, State::Default }) &&
               list->set_local_style(P::TextColor, Color::hex(0xffffff), { Part::Selected, State::Default }) &&
               list->set_local_style(P::Width, 4, { Part::Scrollbar, State::Default }) &&
               list->set_local_style(P::BgOpacity, 220, { Part::Scrollbar, State::Default }) &&
               list->set_local_style(P::BgColor, Color::hex(0xa7c3dc), { Part::Scrollbar, State::Default });
    }

    void changed(Event &event) noexcept {
        auto *dropdown = static_cast<Dropdown *>(event.target());
        char  text[160];

        std::snprintf(text, sizeof(text), "ValueChanged: %u\n%s", ++changes_, dropdown->selected_text());
        if (!status_->set_text(text))
            ready_ = false;
    }

    void reset(Event &) noexcept {
        first_->set_selected(0);
    }

    Font     &font_;
    Dropdown *first_ = nullptr;
    Dropdown *second_ = nullptr;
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

    const int result = examples::run_sdl(root, "Lacon Dropdown", 720, 480, options.frame_limit);

    if (!result)
        std::puts("dropdown SDL example: OK");

    return result;
}
