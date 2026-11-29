"""Single-line UTF-8 Textarea: typing, cursor, deletion and Ready on Enter."""

import lacon as ui
from sdl_app import parse_options, require, run

def main():
    args = parse_options(__doc__)
    font = ui.Font(args.font, 20)
    require(font.valid())
    root = ui.Object()
    require(root.set_size(660, 300))
    require(root.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x182330)))
    require(root.set_local_style(ui.StyleProperty_BgOpacity, 255))
    status = ui.Label(root)
    require(status.set_font(font))
    require(status.set_position(24, 210))
    require(status.set_size(610, 80))
    require(status.set_text('Tab: focus | Home/End | Backspace/Delete | Enter: Ready'))
    require(status.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))

    def field(value, y):
        text = ui.Textarea(root)
        require(text.set_font(font))
        require(text.set_text(value))
        require(text.set_position(24, y))
        require(text.set_size(610, 50))
        require(text.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x263e55)))
        require(text.set_local_style(ui.StyleProperty_BgOpacity, 255))
        require(text.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))

        for side in (ui.StyleProperty_PadLeft, ui.StyleProperty_PadRight,
                     ui.StyleProperty_PadTop, ui.StyleProperty_PadBottom):
            require(text.set_local_style(side, 10))

        selector = ui.StyleSelector()
        selector.part = ui.Part_Cursor
        require(text.set_local_style(ui.StyleProperty_Width, 2, selector))
        require(text.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0xffdb77), selector))
        require(text.set_local_style(ui.StyleProperty_BgOpacity, 255, selector))

        def changed(event):
            require(status.set_text('Characters: {} | Cursor: {}'.format(text.length(), text.cursor_position())))

        def submitted(event):
            require(status.set_text('Ready: ' + text.text()))

        require(text.add_event_handler(ui.EventCode_ValueChanged, changed))
        require(text.add_event_handler(ui.EventCode_Ready, submitted))
        return text

    field('Hello, мир! Type using your keyboard layout.', 28)
    field('A long line scrolls horizontally when the cursor moves beyond the visible field.', 120)
    run(root, 'Lacon / Textarea (Python)', 660, 300, args.frames)
    print('python textarea SDL example: OK')

if __name__ == '__main__':
    main()
