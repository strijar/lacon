"""Shared styles, native virtual dispatch, super calls and scoped drawing."""

import gc
import weakref

import lacon as ui

def expect(error, operation):
    try:
        operation()
    except error:
        return
    raise AssertionError('expected ' + error.__name__)

class Button(ui.Button):
    def __init__(self, parent):
        super().__init__(parent)
        self.calls = []
        self.saved_event = None

    def on_event(self, event):
        super().on_event(event)  # Preserve native Pressed/Released transitions.
        self.calls.append(event.code())
        self.saved_event = event

        if event.code() == ui.EventCode_Clicked:
            event.stop()

class Window(ui.Object):
    def on_draw(self, layer):
        assert super().on_draw(layer)
        self.saved_layer = layer
        expect(RuntimeError, self.destroy)
        expect(RuntimeError, lambda: self.set_size(1, 1))
        fill = ui.FillDescriptor()
        fill.color = ui.Color.hex(0x204060)
        return layer.fill(self.area(), fill)

root = Window()
assert root.set_size(80, 40)
button = Button(root)
assert button.set_size(30, 20)
other = ui.Button(root)
assert other.set_position(40, 0) and other.set_size(30, 20)
shared = ui.Style()
assert shared.set(ui.StyleProperty_BgOpacity, 255)
assert shared.set(ui.StyleProperty_BgColor, ui.Color.hex(0xabcdef))
assert button.add_style(shared) and other.add_style(shared)
expect(RuntimeError, shared.close)
assert button.remove_style(shared) == 1
expect(RuntimeError, shared.close)  # Still borrowed by the other button.
assert button.add_style(shared)

assert button.send_event(ui.EventCode_Pressed)
assert button.state() & ui.State_Pressed
assert button.send_event(ui.EventCode_Released)
assert not button.state() & ui.State_Pressed

def should_not_run(event):
    raise AssertionError('virtual stop must prevent the callback')

assert button.add_event_handler(ui.EventCode_Clicked, should_not_run)
assert button.send_event(ui.EventCode_Clicked)  # The virtual method stops callbacks.
expect(ReferenceError, button.saved_event.code)

# Native parent ownership must also keep the child's Python override alive.
reference = weakref.ref(button)
del button
gc.collect()
assert reference() is not None
button = root.first_child()
assert button is reference()

if hasattr(ui, 'SdlWindow'):
    with ui.DrawBuffer() as buffer:
        assert buffer.allocate(80, 40, ui.render_target_format())
        with ui.SdlWindow('Python virtual drawing', 80, 40) as output:
            with ui.Display(root, buffer, output) as display:
                assert display.refresh() and output.present()
                expect(ReferenceError, root.saved_layer.clip)
                before = buffer.pixels()
                assert shared.set(ui.StyleProperty_BgColor, ui.Color.hex(0x112233))
                root.invalidate()  # Shared mutation follows the native explicit contract.
                assert display.refresh() and before != buffer.pixels()

assert button.remove_style(shared) == 1
assert other.remove_style(shared) == 1
shared.close()
root.destroy()
expect(ReferenceError, button.width)
del button, root, other
gc.collect()
assert reference() is None

class Deleting(ui.Object):
    def on_event(self, event):
        if event.code() == ui.EventCode_User:
            assert not self.send_event(ui.EventCode_Clicked)
            assert event.target() is None and event.stopped()
        else:
            self.destroy()
            assert event.target() is None

obj = Deleting()
assert not obj.send_event(ui.EventCode_User)
obj.destroy()

class Failing(ui.Object):
    def on_event(self, event):
        self.destroy()
        raise ValueError('exception after native deletion')

obj = Failing()
expect(ValueError, lambda: obj.send_event(ui.EventCode_User))
obj.destroy()
print('python shared styles / overrides: OK')
