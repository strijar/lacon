"""Native LVGL line rasterization from a Python on_draw override."""
import math
import lacon as ui
from sdl_app import parse_options, require, run


def point(x, y):
    result = ui.Point()
    result.x, result.y = x, y
    return result


class Lines(ui.Object):
    def __init__(self, parent):
        super().__init__(parent)
        self.opacity = 255
        require(self.set_size(760, 340))
        require(self.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x192a3b)))
        require(self.set_local_style(ui.StyleProperty_BgOpacity, 255))

    def on_draw(self, layer):
        require(super().on_draw(layer))
        origin = self.absolute_position()
        line = ui.LineDescriptor()
        line.opacity = self.opacity

        for panel, width in enumerate((1, 8)):
            cx, cy = origin.x + 190 + panel * 380, origin.y + 105
            for degrees in range(0, 360, 30):
                radians = degrees * math.pi / 180
                start = point(cx, cy)
                end = point(cx + int(math.cos(radians) * 165), cy + int(math.sin(radians) * 80))
                line.start, line.end = (end, start) if degrees % 60 else (start, end)
                line.width = width
                line.color = ui.Color.hex(0xffc557 if degrees % 60 else 0x52c9ee)
                require(layer.line(line))

        # Endpoints outside the object exercise the existing Display clip.
        for index in range(5):
            line.start = point(origin.x - 80, origin.y + 185 + index * 30)
            line.end = point(origin.x + 840, origin.y + 240 + index * 30)
            line.width = 1 + index * 3
            line.color = ui.Color.hex(0x65d6ad)
            require(layer.line(line))
        return True


def main():
    args = parse_options(__doc__)
    font = ui.Font(args.font, 18)
    require(font.valid())
    root = ui.Object()
    require(root.set_size(800, 490))
    require(root.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x101923)))
    require(root.set_local_style(ui.StyleProperty_BgOpacity, 255))
    title = ui.Label(root)
    require(title.set_font(font))
    require(title.set_text('Python / LVGL AA lines: 1 px, 8 px, clipping, opacity'))
    require(title.set_position(20, 12))
    require(title.set_size(760, 30))
    require(title.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))
    scene = Lines(root)
    require(scene.set_position(20, 55))
    button = ui.Button(root)
    require(button.set_position(20, 420))
    require(button.set_size(760, 46))
    require(button.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x285780)))
    require(button.set_local_style(ui.StyleProperty_BgOpacity, 255))
    require(button.set_local_style(ui.StyleProperty_Radius, 10))
    label = ui.Label(button)
    require(label.set_font(font))
    require(label.set_text('Click / Enter: toggle line opacity'))
    require(label.set_position(14, 10))
    require(label.set_size(720, 30))
    require(label.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))

    def toggle(event):
        scene.opacity = 110 if scene.opacity == 255 else 255
        scene.invalidate()

    button.add_event_handler(ui.EventCode_Clicked, toggle)
    run(root, 'Lacon / Lines (Python)', 800, 490, args.frames)
    root.destroy()
    font.close()
    print('python lines SDL example: OK')


if __name__ == '__main__':
    main()
