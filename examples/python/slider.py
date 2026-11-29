"""Native Slider with a Python ValueChanged callback, through SDL."""
import lacon as ui
from sdl_app import parse_options, require, run


def main():
    args = parse_options(__doc__)
    font = ui.Font(args.font, 22)
    require(font.valid())
    root = ui.Object()
    require(root.set_size(620, 240))
    require(root.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x182330)))
    require(root.set_local_style(ui.StyleProperty_BgOpacity, 255))
    caption = ui.Label(root)
    require(caption.set_font(font))
    require(caption.set_size(560, 40))
    require(caption.set_position(30, 35))
    require(caption.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))
    slider = ui.Slider(root)
    require(slider.set_position(60, 140))
    require(slider.set_size(500, 20))
    slider.set_range(-100, 100)
    slider.set_value(25)
    for part, color in ((ui.Part_Main, 0x344456), (ui.Part_Indicator, 0x32b8a0),
                        (ui.Part_Knob, 0xe2f5ed)):
        selector = ui.StyleSelector()
        selector.part = part
        require(slider.set_local_style(ui.StyleProperty_BgOpacity, 255, selector))
        require(slider.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(color), selector))
        require(slider.set_local_style(ui.StyleProperty_Radius, 1000, selector))
    selector = ui.StyleSelector()
    selector.part = ui.Part_Knob
    for side in (ui.StyleProperty_PadLeft, ui.StyleProperty_PadRight,
                 ui.StyleProperty_PadTop, ui.StyleProperty_PadBottom):
        require(slider.set_local_style(side, 5, selector))

    def changed(event):
        require(caption.set_text('Python Slider: {}'.format(slider.value())))

    require(slider.add_event_handler(ui.EventCode_ValueChanged, changed))
    changed(None)
    run(root, 'Lacon / Slider (Python)', 620, 240, args.frames)
    print('python slider SDL example: OK')


if __name__ == '__main__':
    main()
