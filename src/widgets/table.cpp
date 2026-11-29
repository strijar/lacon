/* Adapted from LVGL 9.5 e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/widgets/table/lv_table.c/.h: pointer grid, merge/crop, row measurement,
 * cell drawing, keyboard navigation and scroll_to_selected_cell.
 * C++ adaptation adds cell-local Style, explicit data deleter, persistent selection
 * and virtual cell drawing. LTR, synchronous scrolling; no encoder/animations. */
/*
 * MIT licence
 * Copyright (c) 2025 LVGL Kft
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the “Software”), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

#include "table.hpp"
#include "core/math.hpp"
#include "input/pointer_input.hpp"
#include <cstring>
#include <new>

namespace lacon {

struct Table::Cell {
    char                *text = nullptr;
    Style                style;
    TableCellControl     control = TableCellControl::None;
    void                *data = nullptr;
    TableCellDataDeleter deleter = nullptr;

    ~Cell() noexcept {
        delete[] text;
        if (data && deleter)
            deleter(data);
    }
};

namespace {

bool valid_control(TableCellControl flags) noexcept {
    return (uint8_t(flags) & ~uint8_t(0xf3)) == 0;
}

uint8_t opacity(int32_t value, uint8_t parent) noexcept {
    const uint8_t own = uint8_t(clamp(value, 0, 255));

    return parent >= 253 ? own : uint8_t((uint32_t(own) * parent) >> 8);
}

bool padding(int32_t value) noexcept {
    return value >= 0 && value <= coord_max;
}

} // namespace

Table::Table(Object *parent) noexcept
    : Object(parent) {
    set_scroll_direction(ScrollDirection::Both);
}

Table::~Table() noexcept {
    for (std::size_t i = 0; i < std::size_t(rows_) * columns_; ++i)
        delete cells_[i];

    delete[] cells_;
    delete[] column_widths_;
    delete[] row_heights_;
}

bool Table::set_dimensions(uint32_t rows, uint32_t columns) noexcept {
    if (rows == rows_ && columns == columns_)
        return true;

    if (rows > uint32_t(coord_max) || columns > uint32_t(coord_max / 100) ||
        (columns && std::size_t(rows) > std::size_t(PTRDIFF_MAX) / sizeof(Cell *) / columns))
        return false;

    const std::size_t count = std::size_t(rows) * columns;
    Cell            **cells = count ? new (std::nothrow) Cell *[count] {} : nullptr;
    int32_t          *widths = columns ? new (std::nothrow) int32_t[columns] : nullptr;
    int32_t          *heights = rows ? new (std::nothrow) int32_t[rows] {} : nullptr;

    if ((count && !cells) || (columns && !widths) || (rows && !heights)) {
        delete[] cells;
        delete[] widths;
        delete[] heights;
        return false;
    }

    for (uint32_t c = 0; c < columns; ++c)
        widths[c] = c < columns_ ? column_widths_[c] : 100;

    int64_t total = 0;

    for (uint32_t c = 0; c < columns; ++c)
        total += widths[c];

    if (total > coord_max) {
        delete[] cells;
        delete[] widths;
        delete[] heights;
        return false;
    }

    for (uint32_t r = 0; r < rows_; ++r) {
        for (uint32_t c = 0; c < columns_; ++c) {
            Cell *old = cells_[std::size_t(r) * columns_ + c];

            if (r < rows && c < columns)
                cells[std::size_t(r) * columns + c] = old;
            else
                delete old;
        }
    }

    delete[] cells_;
    delete[] column_widths_;
    delete[] row_heights_;
    cells_ = cells;
    column_widths_ = widths;
    row_heights_ = heights;
    rows_ = rows;
    columns_ = columns;
    normalize_selection();
    pressed_row_ = pressed_column_ = table_cell_none;
    invalidate();
    return true;
}

bool Table::set_row_count(uint32_t rows) noexcept {
    return set_dimensions(rows, columns_);
}

bool Table::set_column_count(uint32_t columns) noexcept {
    return set_dimensions(rows_, columns);
}

bool Table::set_column_width(uint32_t column, int32_t width) noexcept {
    if (column >= columns_ || width < 1 || width > coord_max)
        return false;

    int64_t total = width;

    for (uint32_t c = 0; c < columns_; ++c)
        if (c != column)
            total += column_widths_[c];

    if (total > coord_max)
        return false;

    column_widths_[column] = width;
    invalidate();
    return true;
}

int32_t Table::column_width(uint32_t column) const noexcept {
    return column < columns_ ? column_widths_[column] : 0;
}

int32_t Table::row_height(uint32_t row) const noexcept {
    Size size;

    return row < rows_ && measure_rows(size) ? row_heights_[row] : -1;
}

Table::Cell *Table::cell(uint32_t row, uint32_t column) const noexcept {
    return row < rows_ && column < columns_ ? cells_[std::size_t(row) * columns_ + column] : nullptr;
}

Table::Cell *Table::ensure_cell(uint32_t row, uint32_t column) noexcept {
    if (row >= uint32_t(coord_max) || column >= uint32_t(coord_max / 100))
        return nullptr;

    Cell *entry = cell(row, column);

    if (entry)
        return entry;

    entry = new (std::nothrow) Cell;

    if (!entry)
        return nullptr;

    if (!set_dimensions(max(rows_, row + 1), max(columns_, column + 1))) {
        delete entry;
        return nullptr;
    }

    cells_[std::size_t(row) * columns_ + column] = entry;
    return entry;
}

bool Table::set_cell_value(uint32_t row, uint32_t column, const char *text) noexcept {
    if (!text)
        text = "";

    const std::size_t length = std::strlen(text);

    if (length >= std::size_t(PTRDIFF_MAX))
        return false;

    char *copy = new (std::nothrow) char[length + 1];

    if (!copy)
        return false;

    std::memcpy(copy, text, length + 1);

    Cell *entry = ensure_cell(row, column);

    if (!entry) {
        delete[] copy;
        return false;
    }

    delete[] entry->text;
    entry->text = copy;
    invalidate();

    return true;
}

const char *Table::cell_value(uint32_t row, uint32_t column) const noexcept {
    const Cell *entry = cell(row, column);

    return entry && entry->text ? entry->text : "";
}

bool Table::set_cell_control(uint32_t row, uint32_t column, TableCellControl flags) noexcept {
    if (!valid_control(flags))
        return false;

    Cell *entry = ensure_cell(row, column);

    if (!entry)
        return false;

    entry->control = entry->control | flags;
    normalize_selection();
    invalidate();

    return true;
}

bool Table::clear_cell_control(uint32_t row, uint32_t column, TableCellControl flags) noexcept {
    if (row >= rows_ || column >= columns_ || !valid_control(flags))
        return false;

    Cell *entry = cell(row, column);

    if (entry)
        entry->control = TableCellControl(uint8_t(entry->control) & ~uint8_t(flags));

    invalidate();
    return true;
}

bool Table::has_cell_control(uint32_t row, uint32_t column, TableCellControl flags) const noexcept {
    const Cell *entry = cell(row, column);

    return row < rows_ && column < columns_ && valid_control(flags) &&
           ((entry ? uint8_t(entry->control) : 0) & uint8_t(flags)) == uint8_t(flags);
}

bool Table::set_cell_user_data(uint32_t row, uint32_t column, void *data, TableCellDataDeleter deleter) noexcept {
    Cell *entry = ensure_cell(row, column);

    if (!entry)
        return false;

    if (entry->data != data && entry->data && entry->deleter)
        entry->deleter(entry->data);

    entry->data = data;
    entry->deleter = deleter;
    invalidate();

    return true;
}

void *Table::cell_user_data(uint32_t row, uint32_t column) const noexcept {
    const Cell *entry = cell(row, column);

    return entry ? entry->data : nullptr;
}

bool Table::set_font(const Font &font) noexcept {
    return font.valid() && set_local_style(StyleProperty::TextFont, &font, { Part::Items, State::Default });
}

bool Table::set_cell_font(uint32_t row, uint32_t column, const Font &font) noexcept {
    return font.valid() && set_cell_style(row, column, StyleProperty::TextFont, &font);
}

bool Table::set_cell_style(uint32_t row, uint32_t column, StyleProperty property, int32_t value) noexcept {
    if (style_property_type(property) != StyleValueType::Number)
        return false;

    Cell *entry = ensure_cell(row, column);

    if (!entry || !entry->style.set(property, value))
        return false;

    invalidate();
    return true;
}

bool Table::set_cell_style(uint32_t row, uint32_t column, StyleProperty property, Color value) noexcept {
    if (style_property_type(property) != StyleValueType::Color)
        return false;

    Cell *entry = ensure_cell(row, column);

    if (!entry || !entry->style.set(property, value))
        return false;

    invalidate();
    return true;
}

bool Table::set_cell_style(uint32_t row, uint32_t column, StyleProperty property, const void *value) noexcept {
    if (style_property_type(property) != StyleValueType::Pointer)
        return false;

    Cell *entry = ensure_cell(row, column);

    if (!entry || !entry->style.set(property, value))
        return false;

    invalidate();
    return true;
}

bool Table::remove_cell_style(uint32_t row, uint32_t column, StyleProperty property) noexcept {
    Cell *entry = cell(row, column);

    if (!entry || !entry->style.remove(property))
        return false;

    invalidate();
    return true;
}

State Table::cell_state(uint32_t row, uint32_t column) const noexcept {
    State result = state() & State::Disabled;

    if (row == selected_row_ && column == selected_column_) {
        result = result | State::Checked | (state() & (State::Focused | State::FocusKey | State::Edited));
    }

    if ((state() & State::Scrolled) == State::Default &&
        ((row == pressed_row_ && column == pressed_column_) ||
         (pressed_row_ == table_cell_none && row == selected_row_ && column == selected_column_))) {
        result = result | (state() & State::Pressed);
    }

    return result;
}

StyleValue Table::cell_style(uint32_t row, uint32_t column, StyleProperty property, State state) const noexcept {
    const Cell *entry = cell(row, column);
    StyleValue  value;

    if (entry && entry->style.get(property, value))
        return value;

    return style_value_for_state(property, Part::Items, state);
}

StyleValue Table::cell_style_value(uint32_t row, uint32_t column, StyleProperty property) const noexcept {
    return cell_style(row, column, property, cell_state(row, column));
}

uint32_t Table::merge_end(uint32_t row, uint32_t column) const noexcept {
    while (column + 1 < columns_ && has_cell_control(row, column, TableCellControl::MergeRight))
        ++column;

    return column;
}

uint32_t Table::merge_start(uint32_t row, uint32_t column) const noexcept {
    while (column && has_cell_control(row, column - 1, TableCellControl::MergeRight))
        --column;

    return column;
}

bool Table::text_descriptor(uint32_t row, uint32_t column, State state, TextDescriptor &d) const noexcept {
    d.text = cell_value(row, column);
    d.font = static_cast<const Font *>(cell_style(row, column, StyleProperty::TextFont, state).pointer);
    d.color = cell_style(row, column, StyleProperty::TextColor, state).color;
    d.opacity = opacity(cell_style(row, column, StyleProperty::TextOpacity, state).number, opacity(cell_style(row, column, StyleProperty::Opacity, state).number, draw_opacity()));
    d.letter_space = cell_style(row, column, StyleProperty::TextLetterSpace, state).number;
    d.line_space = cell_style(row, column, StyleProperty::TextLineSpace, state).number;
    d.wrap = !has_cell_control(row, column, TableCellControl::TextCrop);

    const int32_t align = cell_style(row, column, StyleProperty::TextAlign, state).number;

    if (align < 0 || align > int32_t(TextAlign::Right))
        return false;

    d.align = TextAlign(align);
    return true;
}

bool Table::measure_rows(Size &result) const noexcept {
    int64_t total_width = 0, total_height = 0;

    for (uint32_t c = 0; c < columns_; ++c)
        total_width += column_widths_[c];

    for (uint32_t r = 0; r < rows_; ++r) {
        int32_t height = 0;

        for (uint32_t c = 0; c < columns_;) {
            const uint32_t end = merge_end(r, c);
            int32_t        width = 0;

            for (uint32_t i = c; i <= end; ++i)
                width += column_widths_[i];

            const int32_t  left = cell_style(r, c, StyleProperty::PadLeft, State::Default).number;
            const int32_t  right = cell_style(r, c, StyleProperty::PadRight, State::Default).number;
            const int32_t  top = cell_style(r, c, StyleProperty::PadTop, State::Default).number;
            const int32_t  bottom = cell_style(r, c, StyleProperty::PadBottom, State::Default).number;
            const int32_t  minimum = cell_style(r, c, StyleProperty::MinHeight, State::Default).number;
            const int32_t  maximum = cell_style(r, c, StyleProperty::MaxHeight, State::Default).number;
            TextDescriptor d;
            Size           text_size;

            if (!padding(left) || !padding(right) || !padding(top) || !padding(bottom) ||
                minimum < 0 || maximum < minimum || !text_descriptor(r, c, State::Default, d))
                return false;

            if (d.font) {
                if (!d.font->valid())
                    return false;
                if (!d.wrap)
                    text_size.height = d.font->line_height();
                else if (!measure_text(d, max(0, width - left - right), text_size))
                    return false;
            } else if (*d.text) {
                return false; // Empty cells without a font can still draw their backgrounds.
            }

            const int64_t h = int64_t(text_size.height) + top + bottom;

            if (h > coord_max)
                return false;

            height = max(height, clamp(int32_t(h), minimum, min(maximum, coord_max)));
            c = end + 1;
        }

        row_heights_[r] = columns_ ? max(1, height) : 0;
        total_height += row_heights_[r];

        if (total_height > coord_max)
            return false;
    }

    result = { int32_t(total_width), int32_t(total_height) };
    return true;
}

bool Table::measure_content(int32_t, Size &result) const noexcept {
    return measure_rows(result);
}

Size Table::scroll_content_size() const noexcept {
    Size result;

    measure_rows(result);
    return result;
}

Area Table::measured_cell_area(uint32_t row, uint32_t column) const noexcept {
    if (row >= rows_ || column >= columns_)
        return {};

    column = merge_start(row, column);

    const int32_t left = content_space(BorderSide::Left), top = content_space(BorderSide::Top);

    if (left < 0 || top < 0)
        return {};

    int64_t x = int64_t(area().x1) + left - scroll_x();
    int64_t y = int64_t(area().y1) + top - scroll_y();

    for (uint32_t c = 0; c < column; ++c)
        x += column_widths_[c];

    for (uint32_t r = 0; r < row; ++r)
        y += row_heights_[r];

    int64_t        right = x - 1;
    const uint32_t end = merge_end(row, column);

    for (uint32_t c = column; c <= end; ++c)
        right += column_widths_[c];

    const int64_t bottom = y + row_heights_[row] - 1;

    if (x < coord_min || y < coord_min || right > coord_max || bottom > coord_max)
        return {};

    return { int32_t(x), int32_t(y), int32_t(right), int32_t(bottom) };
}

Area Table::cell_area(uint32_t row, uint32_t column) const noexcept {
    Size size;

    return measure_rows(size) ? measured_cell_area(row, column) : Area {};
}

void Table::normalize_selection() noexcept {
    if (selected_row_ >= rows_ || selected_column_ >= columns_)
        clear_selected_cell();
    else {
        const uint32_t start = merge_start(selected_row_, selected_column_);

        if (start != selected_column_) {
            selected_column_ = start;
            ++selection_revision_;
        }
    }
}

void Table::clear_selected_cell() noexcept {
    selected_row_ = selected_column_ = table_cell_none;
    ++selection_revision_;
    invalidate();
}

bool Table::set_selected_cell(uint32_t row, uint32_t column) noexcept {
    if (row >= rows_ || column >= columns_ || scroll_dispatching() || !update_layout())
        return false;

    column = merge_start(row, column);

    const Area    cell_bounds = cell_area(row, column);
    const int32_t left = content_space(BorderSide::Left), top = content_space(BorderSide::Top);
    const int32_t w = content_width(), h = content_height();

    if (cell_bounds.empty() || left < 0 || top < 0 || w <= 0 || h <= 0)
        return false;

    const int32_t x1 = area().x1 + left, y1 = area().y1 + top;
    int32_t       x = scroll_x(), y = scroll_y();

    if (cell_bounds.x1 < x1 || cell_bounds.width() > w)
        x += cell_bounds.x1 - x1;
    else if (cell_bounds.x2 >= x1 + w)
        x += cell_bounds.x2 - (x1 + w - 1);
    if (cell_bounds.y1 < y1 || cell_bounds.height() > h)
        y += cell_bounds.y1 - y1;
    else if (cell_bounds.y2 >= y1 + h)
        y += cell_bounds.y2 - (y1 + h - 1);

    const bool changed = row != selected_row_ || column != selected_column_;

    selected_row_ = row;
    selected_column_ = column;

    if (changed)
        ++selection_revision_;

    const uint64_t revision = selection_revision_;

    invalidate();

    if (!scroll_to(x, y))
        return false; // May have deleted this.

    if (revision != selection_revision_ || !changed)
        return true;

    return send_event(EventCode::ValueChanged);
}

bool Table::hit_cell(Point point, uint32_t &row, uint32_t &column) const noexcept {
    Size size;

    if (!area().contains(point) || !measure_rows(size))
        return false;

    const int32_t left = content_space(BorderSide::Left), top = content_space(BorderSide::Top);
    int64_t       x = int64_t(point.x) - area().x1 - left + scroll_x();
    int64_t       y = int64_t(point.y) - area().y1 - top + scroll_y();

    if (left < 0 || top < 0 || x < 0 || y < 0 || x >= size.width || y >= size.height)
        return false;

    for (row = 0; row < rows_ && y >= row_heights_[row]; ++row)
        y -= row_heights_[row];

    for (column = 0; column < columns_ && x >= column_widths_[column]; ++column)
        x -= column_widths_[column];

    column = merge_start(row, column);
    return row < rows_ && column < columns_;
}

void Table::on_event(Event &event) noexcept {
    const bool pressed = (state() & State::Pressed) != State::Default;

    Object::on_event(event);

    if (event.stopped() || (state() & State::Disabled) != State::Default)
        return;

    if (event.code() == EventCode::Pressed || event.code() == EventCode::Pressing) {
        const auto *input = static_cast<const PointerInput *>(event.param());

        if (input && !input->scrolling()) {
            pressed_row_ = pressed_column_ = table_cell_none;
            hit_cell(input->point(), pressed_row_, pressed_column_);
            invalidate();
        }
        return;
    }

    if (event.code() == EventCode::PressLost || event.code() == EventCode::ScrollBegin) {
        pressed_row_ = pressed_column_ = table_cell_none;
        return;
    }

    if (event.code() == EventCode::Released && pressed) {
        const auto    *input = static_cast<const PointerInput *>(event.param());
        const uint32_t row = pressed_row_, column = pressed_column_;

        pressed_row_ = pressed_column_ = table_cell_none;

        if (input && !input->scrolling() && row < rows_ && column < columns_) {
            if (row == selected_row_ && column == selected_column_)
                send_event(EventCode::ValueChanged); // LVGL also notifies repeated activation.
            else
                set_selected_cell(row, column);
        } else if (!input && selected_row_ < rows_ && selected_column_ < columns_)
            send_event(EventCode::ValueChanged);
        return;
    }

    if (event.code() != EventCode::Key || !rows_ || !columns_)
        return;

    const uint32_t key = event.key();

    if (key != uint32_t(Key::Left) && key != uint32_t(Key::Right) && key != uint32_t(Key::Up) && key != uint32_t(Key::Down))
        return;

    uint32_t row = selected_row_, column = selected_column_;

    if (row >= rows_ || column >= columns_) {
        set_selected_cell(0, 0);
        return;
    }

    if (key == uint32_t(Key::Left)) {
        if (column)
            --column;
        else if (row) {
            --row;
            column = columns_ - 1;
        }
    } else if (key == uint32_t(Key::Right)) {
        column = merge_end(row, column);

        if (column + 1 < columns_)
            ++column;
        else if (row + 1 < rows_) {
            ++row;
            column = 0;
        }
    } else if (key == uint32_t(Key::Up) && row) {
        --row;
    } else if (key == uint32_t(Key::Down) && row + 1 < rows_) {
        ++row;
    }

    set_selected_cell(row, column);
}

bool Table::on_draw(Layer &layer) const noexcept {
    if (!Object::on_draw(layer))
        return false;

    Size       size;
    const Area saved = layer.clip();
    Area       clip;

    if (!area().intersect(saved, clip))
        return true;

    if (!measure_rows(size) || !layer.set_clip(clip))
        return false;

    const int32_t left = content_space(BorderSide::Left), top = content_space(BorderSide::Top);
    bool          ok = left >= 0 && top >= 0;
    int64_t       y = int64_t(area().y1) + top - scroll_y();

    for (uint32_t r = 0; r < rows_ && ok; ++r) {
        const int64_t bottom = y + row_heights_[r] - 1;
        int64_t       x = int64_t(area().x1) + left - scroll_x();

        if (y > clip.y2)
            break;

        if (bottom < clip.y1) {
            y = bottom + 1;
            continue;
        }

        for (uint32_t c = 0; c < columns_ && ok;) {
            const uint32_t end = merge_end(r, c);
            int64_t        right = x - 1;

            for (uint32_t i = c; i <= end; ++i)
                right += column_widths_[i];

            if (x > clip.x2)
                break;

            if (right >= clip.x1) {
                if (x < coord_min || y < coord_min || right > coord_max || bottom > coord_max) {
                    ok = false;
                    break;
                }

                const Area bounds = { int32_t(x), int32_t(y), int32_t(right), int32_t(bottom) };

                ok = on_draw_cell(layer, r, c, bounds);
                layer.set_clip(clip);
            }
            x = right + 1;
            c = end + 1;
        }

        y = bottom + 1;
    }

    layer.set_clip(saved);
    return ok;
}

bool Table::cell_gradient(Gradient &gradient, uint32_t row, uint32_t column, State state) const noexcept {
    const auto *shared = static_cast<const Gradient *>(cell_style(row, column, StyleProperty::BgGradient, state).pointer);

    if (shared && shared->direction() != GradientDirection::None) {
        gradient = *shared;
        return true;
    }

    const int32_t direction = cell_style(row, column, StyleProperty::BgGradientDirection, state).number;

    gradient.disable();
    gradient.clear_stops();
    if (direction == int32_t(GradientDirection::None))
        return true;

    if (direction == int32_t(GradientDirection::Horizontal))
        gradient.set_horizontal();
    else if (direction == int32_t(GradientDirection::Vertical))
        gradient.set_vertical();
    else
        return false; // Complex geometry requires a full Gradient descriptor.

    return gradient.add_stop(uint8_t(clamp(cell_style(row, column, StyleProperty::BgMainStop, state).number, 0, 255)), cell_style(row, column, StyleProperty::BgColor, state).color, uint8_t(clamp(cell_style(row, column, StyleProperty::BgMainOpacity, state).number, 0, 255))) &&
           gradient.add_stop(uint8_t(clamp(cell_style(row, column, StyleProperty::BgGradientStop, state).number, 0, 255)), cell_style(row, column, StyleProperty::BgGradientColor, state).color, uint8_t(clamp(cell_style(row, column, StyleProperty::BgGradientOpacity, state).number, 0, 255)));
}

bool Table::on_draw_cell(Layer &layer, uint32_t row, uint32_t column, Area bounds) const noexcept {
    if (row >= rows_ || column >= columns_ || bounds.empty())
        return false;

    const State      state = cell_state(row, column);
    const uint8_t    opa = opacity(cell_style(row, column, StyleProperty::Opacity, state).number, draw_opacity());
    FillDescriptor   fill;
    BorderDescriptor border;
    TextDescriptor   text;

    if (!cell_gradient(fill.gradient, row, column, state))
        return false;

    fill.color = cell_style(row, column, StyleProperty::BgColor, state).color;
    fill.opacity = opacity(cell_style(row, column, StyleProperty::BgOpacity, state).number, opa);
    fill.radius = cell_style(row, column, StyleProperty::Radius, state).number;
    border.color = cell_style(row, column, StyleProperty::BorderColor, state).color;
    border.opacity = opacity(cell_style(row, column, StyleProperty::BorderOpacity, state).number, opa);
    border.width = cell_style(row, column, StyleProperty::BorderWidth, state).number;
    border.radius = fill.radius;

    const int32_t sides = cell_style(row, column, StyleProperty::BorderSide, state).number;

    if (sides < 0 || (unsigned(sides) & ~15U))
        return false;

    border.sides = BorderSide(sides);

    if (border.width < 0 || border.width > coord_max || fill.radius < 0 || fill.radius > coord_max)
        return false;

    // LVGL expands internal borders by half their width to avoid double grid lines.

    Area          rect = bounds;
    const int32_t half = border.width / 2, remainder = border.width - half;

    if (column && (uint8_t(border.sides) & uint8_t(BorderSide::Left)))
        rect.x1 = max(coord_min, rect.x1 - half);

    if (row && (uint8_t(border.sides) & uint8_t(BorderSide::Top)))
        rect.y1 = max(coord_min, rect.y1 - half);

    if (merge_end(row, column) + 1 < columns_ && (uint8_t(border.sides) & uint8_t(BorderSide::Right)))
        rect.x2 = min(coord_max, rect.x2 + remainder);

    if (row + 1 < rows_ && (uint8_t(border.sides) & uint8_t(BorderSide::Bottom)))
        rect.y2 = min(coord_max, rect.y2 + remainder);

    if (!layer.fill(rect, fill) || !layer.border(rect, border))
        return false;

    if (!*cell_value(row, column))
        return true;

    if (!text_descriptor(row, column, state, text))
        return false;

    const int32_t left = cell_style(row, column, StyleProperty::PadLeft, State::Default).number;
    const int32_t right = cell_style(row, column, StyleProperty::PadRight, State::Default).number;
    const int32_t top = cell_style(row, column, StyleProperty::PadTop, State::Default).number;
    const int32_t bottom = cell_style(row, column, StyleProperty::PadBottom, State::Default).number;

    if (!padding(left) || !padding(right) || !padding(top) || !padding(bottom))
        return false;

    Area text_area = { bounds.x1 + left, bounds.y1 + top, bounds.x2 - right, bounds.y2 - bottom };
    Size size;

    if (text_area.empty())
        return true;

    if (!measure_text(text, text_area.width(), size))
        return false;

    if (text.wrap)
        text_area.y1 += max(0, (text_area.height() - size.height) / 2);

    const Area saved = layer.clip();
    Area       clip;

    if (!bounds.intersect(saved, clip))
        return true;

    if (!layer.set_clip(clip))
        return false;

    const bool ok = layer.text(text_area, text);

    layer.set_clip(saved);
    return ok;
}

} // namespace lacon
