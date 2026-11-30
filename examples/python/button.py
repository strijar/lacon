from sdl_app import setup_keyboard
"""Python counterpart of examples/button: native SDL input, widgets and PNG."""

import argparse
import time

import lacon as ui

# Same original 24x24 PNG as examples/button/icon_png.hpp, transparent white plus.

ICON = bytes.fromhex(
    "89504e470d0a1a0a0000000d4948445200000018000000180806000000e0773d"
    "f80000003249444154789c63f8ffff3f032d314d0d1f7916a083510b462dc06d"
    "01a560d402ca2d18faa968d482c16b015978d40282180038ae293a748bd39900"
    "00000049454e44ae426082"
)

def require(ok):
    if not ok:
        raise RuntimeError('Lacon operation failed')

def style(obj, property, value, state=ui.State_Default):
    selector = ui.StyleSelector()
    selector.state = state
    require(obj.set_local_style(property, value, selector))

class Window(ui.Object):
    def __init__(self, font, icon):
        super().__init__()
        self.clicks = 0
        self.set_clickable(False)
        require(self.set_size(640, 240))
        style(self, ui.StyleProperty_TextColor, ui.Color.hex(0xffffff))
        style(self, ui.StyleProperty_BgColor, ui.Color.hex(0x101923))
        style(self, ui.StyleProperty_BgOpacity, 255)

        self.button = self.make_button(32, 'Click', font, icon)
        self.reset = self.make_button(224, 'Reset', font)
        self.disabled = self.make_button(416, 'Disabled', font)

        require(self.disabled.set_state(ui.State_Disabled))

        self.message = ui.Label(self)
        require(self.message.set_font(font))
        require(self.message.set_position(32, 20))
        require(self.message.set_size(576, 40))
        require(self.message.set_text('Нажмите кнопку — Lacon / Python'))
        require(self.button.add_event_handler(ui.EventCode_Clicked, self.on_click))
        require(self.reset.add_event_handler(ui.EventCode_Clicked, self.on_reset))

    def make_button(self, x, text, font, icon=None):
        button = ui.Button(self)
        require(button.set_position(x, 88))
        require(button.set_size(160, 56))
        style(button, ui.StyleProperty_BgOpacity, 255)
        style(button, ui.StyleProperty_BgColor, ui.Color.hex(0x2463a0))
        style(button, ui.StyleProperty_BgColor, ui.Color.hex(0x169b77), ui.State_Pressed)
        style(button, ui.StyleProperty_BgColor, ui.Color.hex(0x45505c), ui.State_Disabled)
        label = ui.Label(button)
        require(label.set_font(font))
        require(label.set_position(44 if icon else 8, 10))
        require(label.set_size(108 if icon else 144, 36))
        style(label, ui.StyleProperty_TextAlign, ui.TextAlign_Center)
        require(label.set_text(text))

        if icon:
            image = ui.Image(button)
            require(image.set_position(12, 16))
            require(image.set_size(24, 24))
            require(image.set_source(icon))
        return button

    def on_click(self, event):
        self.clicks += 1
        require(self.message.set_text('Clicked: {}'.format(self.clicks)))

    def on_reset(self, event):
        self.clicks = 0
        require(self.message.set_text('Counter reset'))

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('font', help='scalable TrueType/OpenType font')
    parser.add_argument('--frames', type=int, default=0, help='0: until window closes')
    args = parser.parse_args()

    if args.frames < 0:
        parser.error('--frames must be nonnegative')
    if not hasattr(ui, 'SdlWindow'):
        parser.error('configure with LACON_BUILD_PYTHON=ON and LACON_BUILD_SDL_EXAMPLE=ON')

    font = ui.Font(args.font, 24)
    require(font.valid())
    icon = ui.decode_png(ICON)
    require(icon is not None)
    root = Window(font, icon)
    buffer = ui.DrawBuffer()
    require(buffer.allocate(640, 240, ui.render_target_format()))

    # Context order mirrors C++ stack lifetimes; borrowers close first.

    with ui.SdlWindow('Lacon — Python Button / pointer input', 640, 240) as output:
        require(output.valid())

        with ui.Display(root, buffer, output) as display:
            require(display.valid())
            with ui.SdlPointerInput(display) as pointer:
                require(pointer.valid())
                with ui.Group() as group:
                    setup_keyboard(group, root)
                    with ui.SdlKeyboardInput(group) as keyboard, ui.SdlEventLoop(output, pointer, keyboard) as events:
                        require(events.valid())
                        group.focus_next()
                        frames = 0
                        while events.poll():
                            require(display.refresh())
                            require(output.present())
                            frames += 1
                            if args.frames and frames >= args.frames:
                                break
                            time.sleep(0.016)
    print('python button example: OK')

if __name__ == '__main__':
    main()
