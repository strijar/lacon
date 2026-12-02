"""LVGL-style Spinbox: selected decimal digit, range and rollover."""
import lacon as ui
from sdl_app import parse_options, require, run


def main():
    args = parse_options(__doc__)
    font = ui.Font(args.font, 22)
    require(font.valid())
    root = ui.Object()
    require(root.set_size(620, 260))
    require(root.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x182330)))
    require(root.set_local_style(ui.StyleProperty_BgOpacity, 255))
    status = ui.Label(root)
    require(status.set_font(font))
    require(status.set_position(20, 160))
    require(status.set_size(580, 90))
    require(status.set_text('Left/Right: digit | Up/Down: value\nClick a digit. Tab: focus.'))
    require(status.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))

    for index in range(2):
        s = ui.Spinbox(root)
        require(s.valid() and s.set_font(font))
        require(s.set_position(20 + index * 300, 60))
        require(s.set_size(280, 55))
        require(s.set_digit_format(5, 2) if not index else s.set_digit_format(3))
        require(s.set_range(-99999, 99999) if not index else s.set_range(0, 255))
        require(s.set_value(-1234 if not index else 255))
        s.set_rollover(bool(index))
        require(s.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x263e55)))
        require(s.set_local_style(ui.StyleProperty_BgOpacity, 255))
        require(s.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))
        require(s.set_local_style(ui.StyleProperty_PadLeft, 10))
        require(s.set_local_style(ui.StyleProperty_PadTop, 10))
        selector = ui.StyleSelector()
        selector.part = ui.Part_Cursor
        require(s.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0xffdb77), selector))
        require(s.set_local_style(ui.StyleProperty_BgOpacity, 255, selector))
        require(s.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0x182330), selector))

        def changed(event, field=s):
            require(status.set_text('Value: {} | Step: {}\n{}'.format(field.value(), field.step(), field.text())))

        require(s.add_event_handler(ui.EventCode_ValueChanged, changed))

    run(root, 'Lacon / Spinbox (Python)', 620, 260, args.frames)
    print('python spinbox SDL example: OK')

if __name__ == '__main__':
    main()
