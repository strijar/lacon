#include "common/sdl_app.hpp"
#include "widgets/button.hpp"
#include "widgets/label.hpp"
#include "font/font.hpp"
#include <cstdio>
#include <new>

using namespace lacon;
using P = StyleProperty;

// Borrowed templates have static lifetime. CONTENT measures the header row;
// the two remaining rows split the remaining height in a 1:2 ratio.

static constexpr int32_t columns[] = { 120, grid_fr(1), grid_fr(2), grid_template_last };
static constexpr int32_t rows[] = { grid_content, grid_fr(1), grid_fr(2), grid_template_last };

static bool background(Object &object, uint32_t color) noexcept {
    return object.set_local_style(P::BgColor, Color::hex(color)) && object.set_local_style(P::BgOpacity, 255);
}

static Label *label(Object &parent, const char *text) noexcept {
    auto *result = new (std::nothrow) Label(&parent);

    if (!result || !result->set_text(text) || !result->set_width(percent(100)) || !result->set_height(size_content))
        return nullptr;
    return result;
}

static Button *button(Object &parent, const char *text, uint32_t color) noexcept {
    auto *result = new (std::nothrow) Button(&parent);

    if (!result || !result->set_size(120, 44) || !background(*result, color) ||
        !result->set_local_style(P::BgColor, Color::hex(0x169b77), { Part::Main, State::Pressed }) ||
        !result->set_local_style(P::PadTop, 10) || !result->set_local_style(P::PadLeft, 8) ||
        !result->set_local_style(P::PadRight, 8) || !label(*result, text))
        return nullptr;
    return result;
}

class Window : public Object {
  public:
    explicit Window(const Font &font) noexcept {
        if (!set_size(800, 520) || !background(*this, 0x101923) ||
            !set_local_style(P::TextFont, &font) || !set_local_style(P::TextColor, Color::hex(0xffffff)))
            return;

        Label  *title = label(*this, "Grid: 120 px / FR 1 / FR 2; rows CONTENT / FR 1 / FR 2");
        Button *resize = button(*this, "Resize", 0x2463a0);
        Button *align = button(*this, "Align cell", 0x2463a0);
        Button *hide = button(*this, "Hide/show", 0x2463a0);

        panel_ = new (std::nothrow) Object(this);

        if (!title || !resize || !align || !hide || !panel_ || !title->set_position(20, 16) ||
            !resize->set_position(20, 54) || !align->set_position(152, 54) || !hide->set_position(284, 54) ||
            !resize->add_event_handler<&Window::resize>(EventCode::Clicked, this) ||
            !align->add_event_handler<&Window::align>(EventCode::Clicked, this) ||
            !hide->add_event_handler<&Window::hide>(EventCode::Clicked, this) ||
            !panel_->set_position(20, 116) || !panel_->set_size(760, 384) || !background(*panel_, 0x1e2b3b) ||
            !panel_->set_local_style(P::PadLeft, 12) || !panel_->set_local_style(P::PadRight, 12) ||
            !panel_->set_local_style(P::PadTop, 12) || !panel_->set_local_style(P::PadBottom, 12) ||
            !panel_->set_local_style(P::PadColumn, 10) || !panel_->set_local_style(P::PadRow, 10) ||
            !panel_->set_grid_template(columns, rows))
            return;

        Button *header = button(*panel_, "Header: spans all three columns", 0x2463a0);
        Button *tall = button(*panel_, "2 rows", 0x65529c);
        Button *right = button(*panel_, "FR 2", 0x2463a0);

        cell_ = button(*panel_, "Aligned", 0x16765c);
        wide_ = button(*panel_, "Spans two columns", 0x16765c);

        if (!header || !tall || !cell_ || !right || !wide_ ||
            !header->set_grid_cell(GridAlign::Stretch, 0, 3, GridAlign::Start, 0, 1) ||
            !tall->set_grid_cell(GridAlign::Stretch, 0, 1, GridAlign::Stretch, 1, 2) ||
            !cell_->set_size(100, 44) ||
            !cell_->set_grid_cell(GridAlign::Center, 1, 1, GridAlign::Center, 1, 1) ||
            !right->set_grid_cell(GridAlign::Stretch, 2, 1, GridAlign::Stretch, 1, 1) ||
            !wide_->set_grid_cell(GridAlign::Stretch, 1, 2, GridAlign::Stretch, 2, 1))
            return;
        ready_ = update_layout();
    }

    bool ready() const noexcept {
        return ready_;
    }

  private:
    void resize(Event &) noexcept {
        narrow_ = !narrow_;
        ready_ = panel_->set_size(narrow_ ? 560 : 760, narrow_ ? 300 : 384);
    }

    void align(Event &) noexcept {
        alignment_ = (alignment_ + 1) % 4;
        ready_ = cell_->set_grid_cell(GridAlign(alignment_), 1, 1, GridAlign(alignment_), 1, 1);
    }

    void hide(Event &) noexcept {
        wide_->set_hidden(!wide_->hidden());
    }

    Object  *panel_ = nullptr;
    Button  *cell_ = nullptr;
    Button  *wide_ = nullptr;
    unsigned alignment_ = unsigned(GridAlign::Center);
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
        std::fputs("Cannot initialize Grid example\n", stderr);
        return 1;
    }

    const int result = examples::run_sdl(root, "Lacon / Grid", 800, 520, options.frame_limit);

    if (result || !root.ready())
        return 1;

    std::puts("grid SDL example: OK");
    return 0;
}
