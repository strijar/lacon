"""Header-generated API: tree ownership, Python subclassing and UTF-8."""
import gc
import weakref

import lacon


class Window(lacon.Object):
    def __init__(self):
        super().__init__()
        assert self.set_size(320, 200)
        self.button = lacon.Button(self)
        assert self.button.set_position(12, 20)
        assert self.button.set_size(120, 48)
        self.label = lacon.Label(self.button)
        assert self.label.set_size(120, 48)
        assert self.label.set_text('Привет, Python!')

    def caption(self):
        return self.label.text()


window = Window()
assert isinstance(window.button, lacon.Object)
assert window.caption() == 'Привет, Python!'
assert not window.thisown and not window.button.thisown and not window.label.thisown
assert window.button.area().width() == 120
assert window.label.absolute_position().x == 12

# A borrowed alias keeps its native tree alive even after the original wrappers
# become unreachable. Do not call SWIG internals or change thisown manually.
alias = window.first_child().first_child()
owner = weakref.ref(window)
del window
gc.collect()
assert owner() is not None
assert alias.width() == 120
parent = alias.parent()
del alias
gc.collect()
assert parent.height() == 48
assert owner() is not None
del parent
gc.collect()
assert owner() is None

# Discarding a child's proxy must not remove the parent's native child.
root = lacon.Object()
child = lacon.Label(root)
assert child.set_text('owned by parent')
del child
gc.collect()
assert root.first_child() is not None
try:
    root.__init__()
except RuntimeError:
    pass
else:
    raise AssertionError('reinitialization must be rejected')
del root
gc.collect()
# Native Event dispatch calls Python methods/lambdas, supports removal, nested
# delivery and stop. The saved event view must expire when its callback returns.
root = lacon.Object()
button = lacon.Button(root)
log = []
saved = []


def first(event):
    saved.append(event)
    log.append('first')
    assert event.code() == lacon.EventCode_Clicked
    assert event.target() is button
    assert button.remove_event_handler(lacon.EventCode_Clicked, first)
    assert button.add_event_handler(lacon.EventCode_Clicked, added)
    assert button.send_event(lacon.EventCode_Clicked)
    event.stop()
    assert event.stopped()


def added(event):
    log.append('added')


def tail(event):
    log.append('tail')


assert button.add_event_handler(lacon.EventCode_Clicked, first)
assert button.add_event_handler(lacon.EventCode_Clicked, tail)
assert button.send_event(lacon.EventCode_Clicked)
assert log == ['first', 'tail', 'added']
try:
    saved[0].code()
except ReferenceError:
    pass
else:
    raise AssertionError('retained Event must expire')
saved.clear()
assert button.remove_event_handler(lacon.EventCode_Clicked, tail)
assert button.remove_event_handler(lacon.EventCode_Clicked, added)


def failing(event):
    raise ValueError('callback failed')


assert button.add_event_handler(lacon.EventCode_Clicked, failing)
try:
    button.send_event(lacon.EventCode_Clicked)
except ValueError as error:
    assert str(error) == 'callback failed'
else:
    raise AssertionError('callback exception must return to Python')
assert button.remove_event_handler(lacon.EventCode_Clicked, failing)


class Receiver:
    def clicked(self, event):
        log.append('method')


receiver = Receiver()
assert button.add_event_handler(lacon.EventCode_Clicked, receiver.clicked)
assert not button.add_event_handler(lacon.EventCode_Clicked, receiver.clicked)
assert button.remove_event_handler(lacon.EventCode_Clicked, receiver.clicked)
assert button.add_event_handler(lacon.EventCode_Clicked, lambda e: log.append('lambda'))
assert button.send_event(lacon.EventCode_Clicked)
assert log[-1] == 'lambda'
owner = weakref.ref(root)
del button, root
gc.collect()
assert owner() is None
print('python example: OK')
