#include "common/sdl_app.hpp"
#include "widgets/table.hpp"
#include "widgets/button.hpp"
#include "widgets/label.hpp"
#include <new>
#include <cstdio>

using namespace lacon;
using P = StyleProperty;

// Custom controls/data do not require a child widget for every cell.
class StockTable : public Table {
  public:
    explicit StockTable(Object *parent) noexcept
        : Table(parent) {
    }

    bool on_draw_cell(Layer &layer, uint32_t row, uint32_t column, Area bounds) const noexcept override {
        if (!Table::on_draw_cell(layer, row, column, bounds))
            return false;

        if (!has_cell_control(row, column, TableCellControl::Custom1))
            return true;

        FillDescriptor marker;
        Area           dot = { bounds.x2 - 16, bounds.y1 + 10, bounds.x2 - 7, bounds.y1 + 19 };

        marker.color = Color::hex(0x62d394);
        marker.radius = 5;
        return layer.fill(dot, marker);
    }
};

class Window : public Object {
  public:
    explicit Window(Font &font) noexcept
        : font_(font) {
        if (!set_size(760, 480) || !set_local_style(P::BgColor, Color::hex(0x182330)) || !set_local_style(P::BgOpacity, 255))
            return;

        if (!label(*this, "Table: arrows / click / drag / mouse wheel", 20, 12, 720, 32))
            return;

        table_ = new (std::nothrow) StockTable(this);
        status_ = label(*this, "Select a cell; Jump selects the last row and reveals it.", 20, 355, 720, 55);

        if (!table_ || !status_ || !table_->set_font(font_) || !table_->set_position(20, 55) || !table_->set_size(720, 285) ||
            !table_->set_dimensions(18, 4) || !table_->set_column_width(0, 90) || !table_->set_column_width(1, 310) ||
            !table_->set_column_width(2, 240) || !table_->set_column_width(3, 170))
            return;

        const StyleSelector items = { Part::Items, State::Default };
        const StyleSelector selected = { Part::Items, State::Checked };
        const StyleSelector scrollbar = { Part::Scrollbar, State::Default };

        if (!table_->set_local_style(P::BgOpacity, 255, items) || !table_->set_local_style(P::BgColor, Color::hex(0x263e55), items) ||
            !table_->set_local_style(P::TextColor, Color::hex(0xffffff), items) || !table_->set_local_style(P::BorderWidth, 1, items) ||
            !table_->set_local_style(P::BorderColor, Color::hex(0x567086), items) ||
            !table_->set_local_style(P::BgColor, Color::hex(0x487c9b), selected) ||
            !table_->set_local_style(P::BgColor, Color::hex(0x6f91ad), { Part::Items, State::Pressed }) ||
            !table_->set_local_style(P::PadLeft, 12, items) || !table_->set_local_style(P::PadRight, 22, items) ||
            !table_->set_local_style(P::PadTop, 8, items) || !table_->set_local_style(P::PadBottom, 8, items) ||
            !table_->set_local_style(P::Width, 5, scrollbar) || !table_->set_local_style(P::BgOpacity, 220, scrollbar) ||
            !table_->set_local_style(P::BgColor, Color::hex(0xffd777), scrollbar))
            return;

        const char *headers[] = { "ID", "Product / wrapped text", "Status", "Amount" };

        for (uint32_t c = 0; c < 4; ++c) {
            if (!table_->set_cell_value(0, c, headers[c]) ||
                !table_->set_cell_style(0, c, P::TextColor, Color::hex(0xffd777)))
                return;
        }

        for (uint32_t r = 1; r < 18; ++r) {
            char id[20], amount[20];

            std::snprintf(id, sizeof(id), "%u", unsigned(r));
            std::snprintf(amount, sizeof(amount), "%u units", unsigned(r * 7));
            if (!table_->set_cell_value(r, 0, id) || !table_->set_cell_value(r, 1, r == 2 ? "A longer product description that wraps automatically" : "Product") ||
                !table_->set_cell_value(r, 2, "In stock") || !table_->set_cell_value(r, 3, amount) ||
                !table_->set_cell_control(r, 2, TableCellControl::Custom1) ||
                !table_->set_cell_user_data(r, 2, const_cast<char *>("warehouse A")))
                return;
        }

        if (!table_->set_cell_style(2, 1, P::PadLeft, 32) || !table_->set_cell_style(2, 1, P::PadTop, 18) ||
            !table_->set_cell_value(3, 1, "Merged cells: two columns, one drawing") ||
            !table_->set_cell_control(3, 1, TableCellControl::MergeRight) ||
            !table_->set_cell_value(4, 1, "Cropped single-height cell with a very long label") ||
            !table_->set_cell_control(4, 1, TableCellControl::TextCrop) ||
            !table_->set_cell_style(4, 1, P::TextAlign, int32_t(TextAlign::Left)) ||
            !table_->add_event_handler<&Window::changed>(EventCode::ValueChanged, this))
            return;

        auto *jump = new (std::nothrow) Button(this);

        if (!jump || !jump->set_position(20, 420) || !jump->set_size(320, 42) ||
            !jump->set_local_style(P::BgColor, Color::hex(0x365978)) || !jump->set_local_style(P::BgOpacity, 255) ||
            !label(*jump, "Jump to last / first cell", 12, 6, 290, 30) ||
            !jump->add_event_handler<&Window::jump>(EventCode::Clicked, this))
            return;
        ready_ = table_->set_selected_cell(1, 0);
    }

    bool ready() const noexcept {
        return ready_;
    }

  private:
    Label *label(Object &parent, const char *text, int32_t x, int32_t y, int32_t w, int32_t h) noexcept {
        auto *label = new (std::nothrow) Label(&parent);

        if (!label || !label->set_font(font_) || !label->set_text(text) || !label->set_position(x, y) || !label->set_size(w, h) ||
            !label->set_local_style(P::TextColor, Color::hex(0xffffff)))
            return nullptr;
        return label;
    }

    void changed(Event &) noexcept {
        const uint32_t r = table_->selected_row(), c = table_->selected_column();
        const char    *data = static_cast<const char *>(table_->cell_user_data(r, c));
        char           message[180];

        std::snprintf(message, sizeof(message), "Selected (%u, %u): %s\nUser data: %s", unsigned(r), unsigned(c), table_->cell_value(r, c), data ? data : "none");
        if (!status_->set_text(message))
            ready_ = false;
    }

    void jump(Event &) noexcept {
        table_->set_selected_cell(table_->selected_row() == 17 ? 0 : 17, table_->selected_row() == 17 ? 0 : 3);
    }

    Font       &font_;
    StockTable *table_ = nullptr;
    Label      *status_ = nullptr;
    bool        ready_ = false;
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

    const int result = examples::run_sdl(root, "Lacon Table", 760, 480, options.frame_limit);

    if (!result)
        std::puts("table SDL example: OK");
    return result;
}
