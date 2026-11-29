"""Table: local cell styles, merging, data, custom drawing and selected-cell scrolling."""
import lacon as ui
from sdl_app import parse_options, require, run

def selector(part, state=ui.State_Default):
    result = ui.StyleSelector()
    result.part, result.state = part, state
    return result

class StockTable(ui.Table):
    def on_draw_cell(self, layer, row, column, bounds):
        if not ui.Table.on_draw_cell(self, layer, row, column, bounds):
            return False
        if not self.has_cell_control(row, column, ui.TableCellControl_Custom1):
            return True

        dot = ui.Area()
        dot.x1, dot.y1 = bounds.x2 - 16, bounds.y1 + 10
        dot.x2, dot.y2 = bounds.x2 - 7, bounds.y1 + 19
        fill = ui.FillDescriptor()
        fill.color, fill.radius = ui.Color.hex(0x62d394), 5
        return layer.fill(dot, fill)

def main():
    args = parse_options(__doc__)
    font = ui.Font(args.font, 18)
    require(font.valid())
    root = ui.Object()
    require(root.set_size(760, 480))
    require(root.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x182330)))
    require(root.set_local_style(ui.StyleProperty_BgOpacity, 255))

    def label(parent, text, x, y, width, height):
        result = ui.Label(parent)
        require(result.set_font(font) and result.set_text(text))
        require(result.set_position(x, y) and result.set_size(width, height))
        require(result.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))
        return result

    label(root, 'Table: arrows / click / drag / mouse wheel', 20, 12, 720, 32)
    table = StockTable(root)
    require(table.set_font(font))
    require(table.set_position(20, 55) and table.set_size(720, 285))
    require(table.set_dimensions(18, 4))

    for c, width in enumerate((90, 310, 240, 170)):
        require(table.set_column_width(c, width))

    items = selector(ui.Part_Items)

    for prop, value in ((ui.StyleProperty_BgOpacity, 255),
                        (ui.StyleProperty_BgColor, ui.Color.hex(0x263e55)),
                        (ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)),
                        (ui.StyleProperty_BorderWidth, 1),
                        (ui.StyleProperty_BorderColor, ui.Color.hex(0x567086)),
                        (ui.StyleProperty_PadLeft, 12), (ui.StyleProperty_PadRight, 22),
                        (ui.StyleProperty_PadTop, 8), (ui.StyleProperty_PadBottom, 8)):
        require(table.set_local_style(prop, value, items))

    require(table.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x487c9b), selector(ui.Part_Items, ui.State_Checked)))
    require(table.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x6f91ad), selector(ui.Part_Items, ui.State_Pressed)))
    bar = selector(ui.Part_Scrollbar)
    require(table.set_local_style(ui.StyleProperty_Width, 5, bar))
    require(table.set_local_style(ui.StyleProperty_BgOpacity, 220, bar))
    require(table.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0xffd777), bar))

    for c, text in enumerate(('ID', 'Product / wrapped text', 'Status', 'Amount')):
        require(table.set_cell_value(0, c, text))
        require(table.set_cell_style(0, c, ui.StyleProperty_TextColor, ui.Color.hex(0xffd777)))

    for row in range(1, 18):
        values = (str(row), 'A longer product description that wraps automatically' if row == 2 else 'Product', 'In stock', '{} units'.format(row * 7))

        for col, value in enumerate(values):
            require(table.set_cell_value(row, col, value))

        require(table.set_cell_control(row, 2, ui.TableCellControl_Custom1))
        require(table.set_cell_user_data(row, 2, {'warehouse': 'A', 'id': row}))

    require(table.set_cell_style(2, 1, ui.StyleProperty_PadLeft, 32))
    require(table.set_cell_style(2, 1, ui.StyleProperty_PadTop, 18))
    require(table.set_cell_value(3, 1, 'Merged cells: two columns, one drawing'))
    require(table.set_cell_control(3, 1, ui.TableCellControl_MergeRight))
    require(table.set_cell_value(4, 1, 'Cropped single-height cell with a very long label'))
    require(table.set_cell_control(4, 1, ui.TableCellControl_TextCrop))

    status = label(root, '', 20, 355, 720, 55)

    def changed(event):
        r, c = table.selected_row(), table.selected_column()
        require(status.set_text('Selected ({}, {}): {}\nData: {}'.format(r, c, table.cell_value(r, c), table.cell_user_data(r, c))))

    require(table.add_event_handler(ui.EventCode_ValueChanged, changed))
    jump = ui.Button(root)
    require(jump.set_position(20, 420) and jump.set_size(320, 42))
    require(jump.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x365978)))
    require(jump.set_local_style(ui.StyleProperty_BgOpacity, 255))
    label(jump, 'Jump to last / first cell', 12, 6, 290, 30)
    require(jump.add_event_handler(ui.EventCode_Clicked, lambda event: table.set_selected_cell(0, 0) if table.selected_row() == 17 else table.set_selected_cell(17, 3)))
    require(table.set_selected_cell(1, 0))
    run(root, 'Lacon / Table (Python)', 760, 480, args.frames)
    print('python table SDL example: OK')

if __name__ == '__main__':
    main()
