"""Dropdown: root-level popup, scrolling, keyboard selection and cancellation."""

import lacon as ui
from sdl_app import parse_options, require, run


def main():
    args = parse_options(__doc__)
    font = ui.Font(args.font, 20)
    require(font.valid())
    root = ui.Object()
    require(root.set_size(660, 420))
    require(root.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x182330)))
    require(root.set_local_style(ui.StyleProperty_BgOpacity, 255))

    def label(text, x, y, width):
        result = ui.Label(root)
        require(result.set_font(font))
        require(result.set_text(text))
        require(result.set_position(x, y))
        require(result.set_size(width, 100))
        require(result.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))
        return result

    label('Dropdown: Tab / arrows / Enter / Escape', 24, 16, 620)
    status = label('Select a language', 340, 100, 300)
    label('Wheel / drag scroll\nCtrl+Q: quit', 340, 210, 300)
    dropdown = ui.Dropdown(root)
    require(dropdown.set_font(font))
    require(dropdown.set_position(24, 80))
    require(dropdown.set_size(280, 46))
    require(dropdown.set_options('English\nРусский\nDeutsch\nFrançais\nEspañol\nItaliano\nPortuguês\nPolski\nČeština\nSuomi\nSvenska\nDansk'))
    require(dropdown.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x365978)))
    require(dropdown.set_local_style(ui.StyleProperty_BgOpacity, 255))
    require(dropdown.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))
    popup = dropdown.list()  # Borrowed root child; invalidated when Dropdown dies.
    require(popup is not None)
    require(popup.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x263e55)))
    require(popup.set_local_style(ui.StyleProperty_BgOpacity, 255))
    require(popup.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xe4edf5)))
    require(popup.set_local_style(ui.StyleProperty_TextLineSpace, 8))
    for side in (ui.StyleProperty_PadLeft, ui.StyleProperty_PadRight,
                 ui.StyleProperty_PadTop, ui.StyleProperty_PadBottom):
        require(popup.set_local_style(side, 6))
    selector = ui.StyleSelector()
    selector.part = ui.Part_Selected
    require(popup.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x1b897a), selector))
    require(popup.set_local_style(ui.StyleProperty_BgOpacity, 255, selector))
    require(popup.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff), selector))
    selector.part = ui.Part_Scrollbar
    require(popup.set_local_style(ui.StyleProperty_Width, 4, selector))
    require(popup.set_local_style(ui.StyleProperty_BgOpacity, 255, selector))
    require(popup.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0xa7c3dc), selector))

    def changed(event):
        require(status.set_text('Selected: {}\n{}'.format(dropdown.selected(), dropdown.selected_text())))

    require(dropdown.add_event_handler(ui.EventCode_ValueChanged, changed))
    require(root.update_layout())
    require(dropdown.open())
    run(root, 'Lacon / Dropdown (Python)', 660, 420, args.frames)
    print('python dropdown SDL example: OK')


if __name__ == '__main__':
    main()
