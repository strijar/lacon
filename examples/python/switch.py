"""Native Switch with Checked styles and a Python callback, through SDL."""

import lacon as ui
from sdl_app import parse_options, require, run

def main():
    args = parse_options(__doc__)
    font = ui.Font(args.font, 22)
    require(font.valid())
    root = ui.Object()
    require(root.set_size(560, 240))
    require(root.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x182330)))
    require(root.set_local_style(ui.StyleProperty_BgOpacity, 255))
    caption = ui.Label(root)
    require(caption.set_font(font))
    require(caption.set_size(500, 40))
    require(caption.set_position(30, 30))
    require(caption.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))
    switch = ui.Switch(root)
    require(switch.set_position(60, 130))
    require(switch.set_size(100, 40))

    for part, color in ((ui.Part_Main, 0x445467), (ui.Part_Indicator, 0x28a68f),
                        (ui.Part_Knob, 0xf5f8fc)):
        selector = ui.StyleSelector()
        selector.part = part
        require(switch.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(color), selector))
        require(switch.set_local_style(ui.StyleProperty_BgOpacity,
                                       0 if part == ui.Part_Indicator else 255, selector))
        require(switch.set_local_style(ui.StyleProperty_Radius, 1000, selector))

    selector = ui.StyleSelector()
    selector.part, selector.state = ui.Part_Indicator, ui.State_Checked
    require(switch.set_local_style(ui.StyleProperty_BgOpacity, 255, selector))
    selector.part, selector.state = ui.Part_Knob, ui.State_Default

    for side in (ui.StyleProperty_PadLeft, ui.StyleProperty_PadRight,
                 ui.StyleProperty_PadTop, ui.StyleProperty_PadBottom):
        require(switch.set_local_style(side, -4, selector))

    def changed(event):
        require(caption.set_text('Python Switch: ' + ('ON' if switch.checked() else 'OFF')))

    require(switch.add_event_handler(ui.EventCode_ValueChanged, changed))
    switch.set_checked(True)  # Programmatic changes do not send ValueChanged.
    changed(None)
    run(root, 'Lacon / Switch (Python)', 560, 240, args.frames)
    print('python switch SDL example: OK')

if __name__ == '__main__':
    main()
