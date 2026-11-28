"""Container scrolling: wheel, drag, nested axes, shrink and click suppression."""
import lacon as ui
from sdl_app import parse_options, require, run

def style(obj, name, value, part=ui.Part_Main):
    selector = ui.StyleSelector()
    selector.part = part
    require(obj.set_local_style(getattr(ui, 'StyleProperty_' + name), value, selector))

def background(obj, color):
    style(obj, 'BgColor', ui.Color.hex(color))
    style(obj, 'BgOpacity', 255)

def container(obj, direction, flow):
    require(obj.set_scroll_direction(direction))
    require(obj.set_flex_flow(flow))
    background(obj, 0x1e2b3b)

    for side in ('Left', 'Right', 'Top', 'Bottom'):
        style(obj, 'Pad' + side, 12)

    style(obj, 'PadRow', 10)
    style(obj, 'PadColumn', 10)

    for name, value in (('Width', 4), ('BgColor', ui.Color.hex(0x8fb2cf)),
                        ('BgOpacity', 220), ('PadRight', 3), ('PadBottom', 3)):
        style(obj, name, value, ui.Part_Scrollbar)

class Window(ui.Object):
    def __init__(self, font):
        super().__init__()
        self.font, self.clicks, self.narrow = font, 0, False
        require(self.set_size(800, 560))
        background(self, 0x101923)
        style(self, 'TextColor', ui.Color.hex(0xffffff))
        title = self.label(self, 'Scroll: wheel or drag. Drag cards horizontally; the list vertically.')
        require(title.set_position(20, 12))

        for index, (text, callback) in enumerate((('Home', self.home), ('End', self.end),
                                                ('Resize', self.resize), ('Remove last', self.remove))):
            button = self.button(self, text, 160)
            require(button.set_position(20 + 170 * index, 44))
            require(button.add_event_handler(ui.EventCode_Clicked, callback))

        self.status = self.label(self, '')
        require(self.status.set_position(20, 94))
        self.panel = ui.Object(self)
        require(self.panel.set_position(20, 130))
        require(self.panel.set_size(760, 410))
        container(self.panel, ui.ScrollDirection_Vertical, ui.FlexFlow_Column)
        require(self.panel.add_event_handler(ui.EventCode_Scroll, self.changed))
        self.cards = ui.Object(self.panel)
        require(self.cards.set_width(ui.percent(100)))
        require(self.cards.set_height(94))
        container(self.cards, ui.ScrollDirection_Horizontal, ui.FlexFlow_Row)
        background(self.cards, 0x34334d)
        require(self.cards.add_event_handler(ui.EventCode_Scroll, self.changed))

        for index in range(6):
            button = self.button(self.cards, 'Card {}'.format(index + 1), 180)
            require(button.set_height(64))
            require(button.add_event_handler(ui.EventCode_Clicked, self.clicked))

        self.rows = []

        for index in range(12):
            button = self.button(self.panel, 'Row {} - click or drag'.format(index + 1), 160)
            self.rows.append(button)
            require(button.set_width(ui.percent(100)))
            require(button.add_event_handler(ui.EventCode_Clicked, self.clicked))

        require(self.update_layout())
        self.changed(None)

    def label(self, parent, text):
        label = ui.Label(parent)
        require(label.set_font(self.font))
        require(label.set_text(text))
        require(label.set_width(ui.percent(100)))
        require(label.set_height(ui.size_content))
        return label

    def button(self, parent, text, width):
        button = ui.Button(parent)
        require(button.set_size(width, 44))
        background(button, 0x2463a0)
        pressed = ui.StyleSelector()
        pressed.state = ui.State_Pressed
        require(button.set_local_style(ui.StyleProperty_BgColor, ui.Color.hex(0x169b77), pressed))

        for side in ('Left', 'Right', 'Top'):
            style(button, 'Pad' + side, 10)

        self.label(button, text)
        return button

    def changed(self, event):
        require(self.status.set_text('Vertical: {} / {}   Cards: {}   Clicks: {}'.format(
            self.panel.scroll_y(), self.panel.scroll_extent().height, self.cards.scroll_x(), self.clicks)))

    def clicked(self, event):
        self.clicks += 1
        self.changed(event)

    def home(self, event):
        require(self.panel.scroll_to(0, 0))
        require(self.cards.scroll_to(0, 0))
        self.changed(event)

    def end(self, event):
        require(self.panel.scroll_to(0, ui.coord_max))
        self.changed(event)

    def resize(self, event):
        self.narrow = not self.narrow
        require(self.panel.set_size(580 if self.narrow else 760, 300 if self.narrow else 410))
        require(self.update_layout())
        self.changed(event)

    def remove(self, event):
        if self.rows:
            self.rows.pop().destroy()
        require(self.update_layout())
        self.changed(event)

def main():
    args = parse_options(__doc__)
    font = ui.Font(args.font, 18)
    require(font.valid())
    root = Window(font)
    run(root, 'Lacon / Scrolling (Python)', 800, 560, args.frames)
    print('python scroll SDL example: OK')

if __name__ == '__main__':
    main()
