"""Rounded fill/border descriptors from a Python on_draw override."""
import lacon as ui
from sdl_app import parse_options, require, run

class Shapes(ui.Object):
    def __init__(self, parent):
        super().__init__(parent)
        self.radius = 24
        require(self.set_size(760, 300))

    def on_draw(self, layer):
        require(super().on_draw(layer))
        origin = self.absolute_position()

        for index in range(3):
            area = ui.Area()
            area.x1, area.y1 = origin.x + index * 250, origin.y
            area.x2, area.y2 = area.x1 + 219, area.y1 + 139
            fill = ui.FillDescriptor()
            fill.color, fill.radius = ui.Color.hex(0x24635a), self.radius
            fill.opacity = 255 if index != 1 else 100
            border = ui.BorderDescriptor()
            border.color, border.radius = ui.Color.hex(0xeda85a), self.radius
            border.width, border.opacity = (40 if index == 2 else 4), 180
            border.sides = ui.BorderSide_Full if index != 1 else ui.BorderSide_Left | ui.BorderSide_Bottom
            require(layer.fill(area, fill))
            require(layer.border(area, border))
        return True

def main():
    args = parse_options(__doc__)
    font = ui.Font(args.font, 18)
    require(font.valid())
    root = ui.Object()
    require(root.set_size(800, 400))
    require(root.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x101923)))
    require(root.set_local_style(ui.StyleProperty_BgOpacity, 255))
    title = ui.Label(root)
    require(title.set_font(font))
    require(title.set_text('Python descriptors: rounded fill / partial border / thick border'))
    require(title.set_position(20, 20))
    require(title.set_size(760, 40))
    require(title.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))

    # Parent owns children; the subclass constructor receives its parent normally.

    shapes = Shapes(root)
    require(shapes.set_position(20, 100))
    run(root, 'Lacon / Rounded descriptors (Python)', 800, 400, args.frames)
    print('python rect SDL example: OK')


if __name__ == '__main__':
    main()
