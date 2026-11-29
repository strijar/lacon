// LVGL Table adaptation; provenance and MIT notice: table.cpp.
#ifndef LACON_WIDGETS_TABLE_HPP
#define LACON_WIDGETS_TABLE_HPP

#include "core/object.hpp"
#include "draw/draw.hpp"

namespace lacon {

enum class TableCellControl : uint8_t {
    None = 0,
    MergeRight = 1,
    TextCrop = 2,
    Custom1 = 16,
    Custom2 = 32,
    Custom3 = 64,
    Custom4 = 128
};

constexpr TableCellControl operator|(TableCellControl a, TableCellControl b) noexcept {
    return TableCellControl(uint8_t(a) | uint8_t(b));
}

constexpr uint32_t table_cell_none = UINT32_MAX;

using TableCellDataDeleter = void (*)(void *);

// One pointer per cell, allocated data only for populated cells; no child Objects.
// Defaults: empty table, 100px columns, automatic row heights, scrolling on both axes.
// Text is copied; fonts are borrowed. Part::Items styles apply to all cells.
// Local cell properties override Items in every state. Default-state metrics are
// stable across selection; selected cells use Checked plus Focused/FocusKey/Edited/
// Pressed, Disabled applies to every cell. Covered cells retain their data.

class Table : public Object {
  public:
    explicit Table(Object *parent = nullptr) noexcept;
    ~Table() noexcept override;

    bool focusable() const noexcept override {
        return true;
    }

    // Transactional grid resize. Drops cells outside the new rectangle.
    // Removing the selected cell clears selection without ValueChanged.

    bool     set_dimensions(uint32_t rows, uint32_t columns) noexcept;
    bool     set_row_count(uint32_t rows) noexcept;
    bool     set_column_count(uint32_t columns) noexcept;

    uint32_t row_count() const noexcept {
        return rows_;
    }

    uint32_t column_count() const noexcept {
        return columns_;
    }

    bool    set_column_width(uint32_t column, int32_t width) noexcept;
    int32_t column_width(uint32_t column) const noexcept;
    int32_t row_height(uint32_t row) const noexcept; // -1 on invalid style/measurement.

    // Like LVGL, setters for cell data grow the table as necessary. On failure
    // old data is retained; growth/creation of an empty cell may already succeed.

    bool        set_cell_value(uint32_t row, uint32_t column, const char *text) noexcept;
    const char *cell_value(uint32_t row, uint32_t column) const noexcept;
    bool        set_cell_control(uint32_t row, uint32_t column, TableCellControl flags) noexcept; // OR
    bool        clear_cell_control(uint32_t row, uint32_t column, TableCellControl flags) noexcept;
    bool        has_cell_control(uint32_t row, uint32_t column, TableCellControl flags) const noexcept;

    // Borrowed by default. With a deleter, ownership transfers only on success.
    // Called on replacement, shrink and destruction; must not dispatch events,
    // access the tree/table, delete Objects or throw. Reassigning the same pointer
    // may change its deleter without destroying it. Never share owned data twice.

    bool  set_cell_user_data(uint32_t row, uint32_t column, void *data, TableCellDataDeleter deleter = nullptr) noexcept;
    void *cell_user_data(uint32_t row, uint32_t column) const noexcept;

    bool       set_font(const Font &font) noexcept;
    bool       set_cell_gradient(uint32_t row, uint32_t column, const Gradient *gradient) noexcept {
        return set_cell_style(row, column, StyleProperty::BgGradient, gradient);
    }

    bool       set_cell_font(uint32_t row, uint32_t column, const Font &font) noexcept;
    bool       set_cell_style(uint32_t row, uint32_t column, StyleProperty property, int32_t value) noexcept;
    bool       set_cell_style(uint32_t row, uint32_t column, StyleProperty property, Color value) noexcept;
    bool       set_cell_style(uint32_t row, uint32_t column, StyleProperty property, const void *value) noexcept;
    bool       remove_cell_style(uint32_t row, uint32_t column, StyleProperty property) noexcept;
    StyleValue cell_style_value(uint32_t row, uint32_t column, StyleProperty property) const noexcept;

    // Out of range fails unchanged. A covered column selects the merged owner.
    // Reveals the cell synchronously even when already selected; oversized cells
    // align their leading edge. ValueChanged(null) only for a changed selection.
    // Scroll and ValueChanged callbacks may delete this: false means invalid
    // geometry/reentrant scroll or deletion; do not access this after deletion.
    // Nested selection from ValueChanged/ScrollEnd wins. During ScrollBegin/Scroll
    // selection is rejected unchanged, matching Object's scroll reentry contract.
    // No stale outer ValueChanged is sent after nested selection.
    // Pointer/Enter activation also emits ValueChanged for an unchanged cell.

    bool     set_selected_cell(uint32_t row, uint32_t column) noexcept;
    void     clear_selected_cell() noexcept; // Silent.
    uint32_t selected_row() const noexcept {
        return selected_row_;
    }

    uint32_t selected_column() const noexcept {
        return selected_column_;
    }

    Area cell_area(uint32_t row, uint32_t column) const noexcept; // Absolute, merged; empty on error.

    void on_event(Event &event) noexcept override;
    bool on_draw(Layer &layer) const noexcept override;

    // Native/Python custom cell drawing. Called only for visible merged owners,
    // with the table clip active. Call Table::on_draw_cell for default drawing,
    // then enqueue overlays; restore any changed clip. No mutation or events.
    // bounds is a value, safe to retain; Layer remains callback-scoped.

    virtual bool on_draw_cell(Layer &layer, uint32_t row, uint32_t column, Area bounds) const noexcept;

  protected:
    bool measure_content(int32_t available_width, Size &result) const noexcept override;
    Size scroll_content_size() const noexcept override;

  private:
    struct Cell;
    Cell      *cell(uint32_t row, uint32_t column) const noexcept;
    Cell      *ensure_cell(uint32_t row, uint32_t column) noexcept;
    uint32_t   merge_end(uint32_t row, uint32_t column) const noexcept;
    uint32_t   merge_start(uint32_t row, uint32_t column) const noexcept;
    bool       cell_gradient(Gradient &gradient, uint32_t row, uint32_t column, State state) const noexcept;
    State      cell_state(uint32_t row, uint32_t column) const noexcept;
    StyleValue cell_style(uint32_t row, uint32_t column, StyleProperty property, State state) const noexcept;
    bool       text_descriptor(uint32_t row, uint32_t column, State state, TextDescriptor &d) const noexcept;
    bool       measure_rows(Size &result) const noexcept;
    Area       measured_cell_area(uint32_t row, uint32_t column) const noexcept;
    bool       hit_cell(Point point, uint32_t &row, uint32_t &column) const noexcept;
    void       normalize_selection() noexcept;

    Cell   **cells_ = nullptr;
    int32_t *column_widths_ = nullptr;
    int32_t *row_heights_ = nullptr; // Recomputed for current borrowed styles/fonts.
    uint32_t rows_ = 0, columns_ = 0;
    uint32_t selected_row_ = table_cell_none, selected_column_ = table_cell_none;
    uint64_t selection_revision_ = 0;
    uint32_t pressed_row_ = table_cell_none, pressed_column_ = table_cell_none;
};

} // namespace lacon
#endif
