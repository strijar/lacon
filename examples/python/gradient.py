"""LVGL gradients: shared/local styles and copied Python draw descriptors."""
import lacon as ui
from sdl_app import parse_options, require, run

def point(x, y):
    value = ui.Point()
    value.x, value.y = x, y
    return value


def gradient():
    value = ui.Gradient()
    require(value.add_stop(0, ui.Color.hex(0x22d3ee)))
    require(value.add_stop(100, ui.Color.hex(0x6366f1), 50))
    require(value.add_stop(255, ui.Color.hex(0xfb7185)))
    return value

class Painted(ui.Object):
    def __init__(self, parent, value):
        super().__init__(parent)
        self.fill = ui.FillDescriptor()
        self.fill.radius = 28
        self.fill.set_gradient(value)  # Independent copy, including all stops.
        value.close()                 # Safe before the task is even submitted.

    def on_draw(self, layer):
        require(super().on_draw(layer))
        return layer.fill(self.area(), self.fill)

def main():
    args = parse_options(__doc__)
    font = ui.Font(args.font, 18)
    require(font.valid())
    root = ui.Object()
    require(root.set_size(800, 440))
    require(root.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x182431)))
    require(root.set_local_style(ui.StyleProperty_BgOpacity, 255))

    shared = ui.Style()
    value = gradient()
    value.set_horizontal()
    require(shared.set_gradient(value))

    for index in range(3):
        if index == 0:
            card = ui.Object(root)
            require(card.add_style(shared))
        elif index == 1:
            local = gradient()
            local.set_radial(point(ui.percent(50), ui.percent(50)), point(ui.percent(100), ui.percent(50)))
            card = ui.Object(root)
            require(card.set_gradient(local))
            del local  # Object retains the descriptor until native destruction.
        else:
            copied = gradient()
            copied.set_conical(point(ui.percent(50), ui.percent(50)), 0, 120, ui.GradientExtend_Repeat)
            card = Painted(root, copied)
        require(card.set_position(20 + index * 260, 80))
        require(card.set_size(240, 230))
        require(card.set_local_style(ui.StyleProperty_BgOpacity, 255))
        require(card.set_local_style(ui.StyleProperty_Radius, 28))

        title = ui.Label(root)
        require(title.set_font(font))
        require(title.set_text(('Shared Style', 'Local radial', 'Copied draw descriptor')[index]))
        require(title.set_position(20 + index * 260, 35))
        require(title.set_size(250, 35))
        require(title.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))

    button = ui.Button(root)
    require(button.set_position(20, 350))
    require(button.set_size(760, 54))
    require(button.add_style(shared))
    require(button.set_local_style(ui.StyleProperty_BgOpacity, 255))
    require(button.set_local_style(ui.StyleProperty_Radius, 18))

    def toggle(event):
        if value.direction() == ui.GradientDirection_Horizontal:
            value.set_vertical()
        else:
            value.set_horizontal()
        root.invalidate()

    button.add_event_handler(ui.EventCode_Clicked, toggle)
    label = ui.Label(button)
    require(label.set_font(font))
    require(label.set_text('Click / Enter to change the shared gradient'))
    require(label.set_position(16, 14))
    require(label.set_size(720, 32))
    require(label.set_local_style(ui.StyleProperty_TextColor, ui.Color.hex(0xffffff)))

    run(root, 'Lacon / Gradients (Python)', 800, 440, args.frames)
    root.destroy()
    shared.close()
    value.close()
    print('python gradient SDL example: OK')

if __name__ == '__main__':
    main()
