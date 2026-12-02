"""Screen keyboard: built-in English/numbers, a copied Russian map and two editors."""

import lacon as ui
from sdl_app import parse_options, require, run

def selector(part, state=ui.State_Default):
    result = ui.StyleSelector()
    result.part, result.state = part, state
    return result

def russian():
    mapping = ui.KeyboardMap()

    for row in ('йцукенгшщзхъ', 'фывапролджэ', 'ячсмитьбюё'):
        for letter in row:
            require(mapping.add_key(letter))
        require(mapping.new_row())

    require(mapping.add_key('EN', 2, ui.KeyboardAction_ChangeMode, ui.KeyboardMode_TextLower))
    require(mapping.add_key('1#', 2, ui.KeyboardAction_ChangeMode, ui.KeyboardMode_Special))
    require(mapping.add_key('Left', 2, ui.KeyboardAction_Left))
    require(mapping.add_key(' ', 6))
    require(mapping.add_key('Right', 2, ui.KeyboardAction_Right))
    require(mapping.add_key('Back', 3, ui.KeyboardAction_Backspace))
    require(mapping.add_key('Enter', 3, ui.KeyboardAction_Enter))
    require(mapping.add_key('OK', 2, ui.KeyboardAction_Ready))

    return mapping

def main():
    args = parse_options(__doc__)
    font = ui.Font(args.font, 20)
    require(font.valid())
    root = ui.Object()
    require(root.set_size(960, 560))
    require(root.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x182330)))
    require(root.set_local_style(ui.StyleProperty_BgOpacity, 255))
    keyboard = ui.Keyboard(root)
    status = ui.Label(root)
    require(status.set_position(20, 170) and status.set_size(920, 35) and status.set_font(font))
    require(status.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))
    require(status.set_text('Click a field, then type. Lang switches EN / RU; 1# opens punctuation.'))

    def focus(event):
        keyboard.set_textarea(event.target())

    fields = []

    for x, width, height, text, one_line in ((20, 440, 48, 'One line / одна строка', True),
                                            (480, 460, 105, 'Multiline\nНесколько строк', False)):
        field = ui.Textarea(root)
        require(field.set_font(font) and field.set_one_line(one_line) and field.set_text(text))
        require(field.set_position(x, 45) and field.set_size(width, height))

        for prop, value in ((ui.StyleProperty_BgColor, ui.Color.hex(0x263e55)),
                            (ui.StyleProperty_BgOpacity, 255),
                            (ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)),
                            (ui.StyleProperty_PadLeft, 8), (ui.StyleProperty_PadTop, 8)):
            require(field.set_local_style(prop, value))

        require(field.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0xffd777), selector(ui.Part_Cursor)))
        require(field.set_local_style(ui.StyleProperty_BgOpacity, 255, selector(ui.Part_Cursor)))
        require(field.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0x182330), selector(ui.Part_Cursor)))
        require(field.add_event_handler(ui.EventCode_Focused, focus))
        require(field.add_event_handler(ui.EventCode_Ready, lambda e: status.set_text('Textarea Ready: one-line Enter or keyboard OK.')))
        fields.append(field)

    require(keyboard.set_font(font))
    require(keyboard.set_position(20, 225) and keyboard.set_size(920, 315))
    require(keyboard.set_local_style(ui.StyleProperty_PadRow, 6))
    require(keyboard.set_local_style(ui.StyleProperty_PadColumn, 5))

    for prop, value in ((ui.StyleProperty_BgOpacity, 255),
                        (ui.StyleProperty_BgColor, ui.Color.hex(0x29455c)),
                        (ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)),
                        (ui.StyleProperty_Radius, 5)):
        require(keyboard.set_local_style(prop, value, selector(ui.Part_Items)))

    for state, color in ((ui.State_Checked, 0x4c627c), (ui.State_FocusKey, 0x97752f), (ui.State_Pressed, 0x4c96b5)):
        require(keyboard.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(color), selector(ui.Part_Items, state)))

    with russian() as mapping:
        require(keyboard.set_map(ui.KeyboardMode_User1, mapping))

    # The map is copied: closing the builder above does not invalidate the keys.
    keyboard.set_textarea(fields[0])

    for x, caption, mode in ((20, '123', ui.KeyboardMode_Number), (140, 'EN', ui.KeyboardMode_TextLower), (260, 'RU', ui.KeyboardMode_User1)):
        # Plain clickable selectors preserve the editor's Group focus.
        button = ui.Object(root)
        require(button.set_position(x, 108) and button.set_size(105, 42))
        require(button.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x365978)))
        require(button.set_local_style(ui.StyleProperty_BgOpacity, 255))
        label = ui.Label(button)
        require(label.set_font(font) and label.set_text(caption))
        require(label.set_position(30, 7) and label.set_size(70, 30))
        require(label.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))
        require(button.add_event_handler(ui.EventCode_Clicked, lambda event, selected=mode: keyboard.set_mode(selected)))

    require(keyboard.add_event_handler(ui.EventCode_Ready, lambda e: status.set_text('Keyboard Ready; no automatic hiding.')))
    require(keyboard.add_event_handler(ui.EventCode_Cancel, lambda e: status.set_text('Cancel: application decides whether to hide the keyboard.')))
    require(keyboard.move_before(None))
    run(root, 'Lacon / Keyboard: EN + RU (Python)', 960, 560, args.frames)

    print('python keyboard SDL example: OK')

if __name__ == '__main__':
    main()
