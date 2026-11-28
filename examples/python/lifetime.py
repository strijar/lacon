"""Immediate tree deletion, stale aliases/arguments and nested callbacks."""
import gc
import weakref

import lacon as ui

def deleted(call):
    try:
        call()
    except ReferenceError:
        return
    raise AssertionError('a deleted native Object was used')

root = ui.Object()
assert root.set_size(320, 200)
child = ui.Button(root)
leaf = ui.Label(child)
alias = root.first_child()
leaf_alias = alias.first_child()
sibling = ui.Button(root)
assert sibling.set_size(40, 30)

child.destroy()
child.destroy()  # Idempotent; no second native delete.

for obj in (child, leaf, alias, leaf_alias):
    deleted(obj.width)

deleted(lambda: sibling.move_before(child))
deleted(lambda: sibling.move_before(alias))
deleted(lambda: ui.Label(child))

assert root.first_child().width() == 40
assert root.last_child().height() == 30

# A borrowed Image source is retained even after its original proxy disappears.

image = ui.Image(root)
buffer = ui.DrawBuffer()
assert buffer.allocate(4, 4, ui.ColorFormat_ARGB8888)
assert image.set_source(buffer)
buffer_ref = weakref.ref(buffer)
del buffer, image
gc.collect()
assert buffer_ref() is not None
root.last_child().destroy()
assert buffer_ref() is None  # Cleanup happens after delete returns, not in C++ dtor.


class Receiver:
    def event(self, event):
        raise AssertionError('this registration should never run')

receiver = Receiver()
receiver_ref = weakref.ref(receiver)

assert sibling.add_event_handler(ui.EventCode_Clicked, receiver.event)
del receiver
assert receiver_ref() is not None
sibling.destroy()
assert receiver_ref() is None
root.destroy()
root.destroy()
deleted(root.first_child)

# Delete the parent while two nested stack Events are active on its child.

root = ui.Object()
child = ui.Button(root)
peer = ui.Label(root)
alias = root.first_child()
saved = []
log = []

def nested(event):
    log.append('nested')
    saved.append(event)
    root.destroy()
    assert event.target() is None and event.stopped()
    deleted(peer.text)

def outer(event):
    log.append('outer')
    saved.append(event)
    assert not child.send_event(ui.EventCode_User)
    assert event.target() is None and event.stopped()
    assert event.code() == ui.EventCode_Clicked
    deleted(alias.width)

def unreachable(event):
    raise AssertionError('dispatch continued after deleting its target')

assert child.add_event_handler(ui.EventCode_Clicked, outer)
assert child.add_event_handler(ui.EventCode_Clicked, unreachable)
assert child.add_event_handler(ui.EventCode_User, nested)
assert not child.send_event(ui.EventCode_Clicked)
assert log == ['outer', 'nested']

for event in saved:
    deleted(event.code)

child.destroy()
root.destroy()
del saved, event, child, peer, alias, root
gc.collect()  # Root finalizers see the dead state and cannot double-delete.

# Destroy followed by a Python exception must preserve that exception.

root = ui.Object()

def destroy_and_raise(event):
    root.destroy()
    raise ValueError('deleted during callback')

assert root.add_event_handler(ui.EventCode_Clicked, destroy_and_raise)
try:
    root.send_event(ui.EventCode_Clicked)
except ValueError as error:
    assert str(error) == 'deleted during callback'
else:
    raise AssertionError('callback exception was lost')

deleted(root.width)
del root
gc.collect()
print('python lifetime example: OK')
