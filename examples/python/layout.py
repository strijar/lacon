"""Visual Flex demo: grow/min-max, wrapping, percentages and content sizing."""
import lacon as ui
from sdl_app import parse_options, require, run

def set_style(obj, name, value):
    require(obj.set_local_style(getattr(ui, 'StyleProperty_' + name), value))

def background(obj, color):
    set_style(obj, 'BgColor', ui.Color.hex(color))
    set_style(obj, 'BgOpacity', 255)

def padding(obj, value):
    for side in ('Left', 'Right', 'Top', 'Bottom'):
        set_style(obj, 'Pad' + side, value)

class Window(ui.Object):
    def __init__(self, font):
        super().__init__()
        self.font = font
        self.narrow = False
        self.reversed = False
        require(self.set_size(800, 520))
        require(self.set_flex_flow(ui.FlexFlow_Column))
        padding(self, 20)
        set_style(self, 'PadRow', 12)
        background(self, 0x101923)
        set_style(self, 'TextColor', ui.Color.hex(0xffffff))
        self.make_label(self, 'Layout / Flex - try Resize, Reverse and Hide/show')

        controls = self.make_row(self, ui.FlexFlow_Row)

        for caption, callback in (('Resize', self.resize), ('Reverse', self.reverse),
                                  ('Hide/show Two', self.hide)):
            button = self.make_button(controls, caption, 170)
            require(button.add_event_handler(ui.EventCode_Clicked, callback))

        self.panel = ui.Object(self)
        require(self.panel.set_width(ui.percent(100)))
        require(self.panel.set_height(ui.size_content))
        require(self.panel.set_flex_flow(ui.FlexFlow_Column))
        padding(self.panel, 12)
        set_style(self.panel, 'PadRow', 12)
        background(self.panel, 0x1e2b3b)
        self.make_label(self.panel, 'Fixed 100 / grow 1 (max 180) / grow 2')

        grow = self.make_row(self.panel, ui.FlexFlow_Row)
        fixed = self.make_button(grow, '100 px', 100)
        small = self.make_button(grow, 'grow 1', 0)
        large = self.make_button(grow, 'grow 2', 0)
        require(small.set_flex_grow(1))
        require(large.set_flex_grow(2))
        set_style(small, 'MinWidth', 80)
        set_style(small, 'MaxWidth', 180)
        background(small, 0x16765c)
        background(large, 0x65529c)

        for box in (fixed, small, large):
            box.set_clickable(False)

        self.make_label(self.panel, 'Wrap + content height (buttons are 130 px)')
        self.wrap = self.make_row(self.panel, ui.FlexFlow_RowWrap)
        self.make_button(self.wrap, 'One', 130)
        self.second = self.make_button(self.wrap, 'Two', 130)
        self.make_button(self.wrap, 'Three', 130)
        self.make_button(self.wrap, 'Four', 130)
        require(self.update_layout())

    def make_label(self, parent, text):
        label = ui.Label(parent)
        require(label.set_font(self.font))
        require(label.set_text(text))
        require(label.set_width(ui.percent(100)))
        require(label.set_height(ui.size_content))
        return label

    def make_row(self, parent, flow):
        row = ui.Object(parent)
        require(row.set_width(ui.percent(100)))
        require(row.set_height(ui.size_content))
        require(row.set_flex_flow(flow))
        set_style(row, 'PadColumn', 10)
        set_style(row, 'PadRow', 10)
        return row

    def make_button(self, parent, text, width):
        button = ui.Button(parent)
        require(button.set_size(width, 44))
        background(button, 0x2463a0)
        pressed = ui.StyleSelector()
        pressed.state = ui.State_Pressed
        require(button.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x169b77), pressed))
        set_style(button, 'PadLeft', 8)
        set_style(button, 'PadRight', 8)
        set_style(button, 'PadTop', 10)
        label = self.make_label(button, text)
        set_style(label, 'TextAlign', ui.TextAlign_Center)
        return button

    def resize(self, event):
        self.narrow = not self.narrow
        require(self.panel.set_width(420 if self.narrow else ui.percent(100)))

    def reverse(self, event):
        self.reversed = not self.reversed
        require(self.wrap.set_flex_flow(ui.FlexFlow_RowWrapReverse if self.reversed else ui.FlexFlow_RowWrap))

    def hide(self, event):
        self.second.set_hidden(not self.second.hidden())

def main():
    args = parse_options(__doc__)
    font = ui.Font(args.font, 18)
    require(font.valid())
    root = Window(font)
    run(root, 'Lacon / Layout + Flex (Python)', 800, 520, args.frames)
    print('python layout SDL example: OK')

if __name__ == '__main__':
    main()
