# Included by SWIG in lacon.py. Policies are shared by generated classes;
# widgets and their rendering remain the native header-generated implementation.
import threading as _threading
import types as _types
import weakref as _weakref


# Capsules have no Python owner/callback/resource references. This index keeps
# observers alive even when a native child has no Python proxy. Dead entries are
# reclaimed on a Python boundary; old proxies retain their own dead capsule.
_lifetimes = {}
_roots = _weakref.WeakSet()
_sweeping = False


def _sweep():
    global _sweeping
    if _sweeping:
        return
    _sweeping = True
    try:
        for address, lifetime in tuple(_lifetimes.items()):
            if not _python_alive(lifetime) and _lifetimes.get(address) is lifetime:
                del _lifetimes[address]
        for root in tuple(_roots):
            if hasattr(root, '_handlers'):
                root._handlers[:] = [record for record in root._handlers
                                     if _python_alive(record[0])]
            directors = getattr(root, '_directors', {})
            for lifetime in tuple(directors):
                if not _python_alive(lifetime):
                    directors.pop(lifetime, None)
            styles = getattr(root, '_styles', {})
            for lifetime in tuple(styles):
                if not _python_alive(lifetime):
                    styles.pop(lifetime, None)
            table_data = getattr(root, '_table_data', {})
            for lifetime in tuple(table_data):
                if not _python_alive(lifetime):
                    table_data.pop(lifetime, None)
            resources = getattr(root, '_resources', {})
            for lifetime in tuple(resources):
                if not _python_alive(lifetime):
                    resources.pop(lifetime, None)
    finally:
        _sweeping = False


def _register(obj):
    address = int(obj.this)
    lifetime = _lifetimes.get(address)
    if lifetime is None or not _python_alive(lifetime):
        lifetime = _python_watch(obj)
        _lifetimes[address] = lifetime
    obj._lifetime = lifetime


def _main_thread():
    if _threading.current_thread() is not _threading.main_thread():
        raise RuntimeError('Lacon Python API must run on the main thread')


def _check(self):
    _main_thread()
    _sweep()
    if getattr(self, 'this', None) is None:
        raise ReferenceError('native resource is closed or uninitialized')
    if isinstance(self, Object) and not _python_alive(self._lifetime):
        raise ReferenceError('native Object has been destroyed')


def _owner(obj):
    return getattr(obj, '_tree_owner', obj)


def _tree_constructor(original):
    def initialize(self, parent=None):
        _main_thread()
        _require_not_drawing()
        if hasattr(self, 'this'):
            raise RuntimeError('Object is already initialized')
        if parent is not None:
            if not isinstance(parent, Object):
                raise TypeError('parent must be an Object or None')
            _check(parent)
        original(self, parent)
        try:
            _register(self)
            if parent is not None:
                self._tree_owner = _owner(parent)
                if type(self) not in _object_classes:
                    if not hasattr(self._tree_owner, '_directors'):
                        self._tree_owner._directors = {}
                    self._tree_owner._directors[self._lifetime] = self
            self.thisown = False  # Never let SWIG delete a stale numeric pointer.
            if parent is None:
                # No reference to self in the finalizer: Python cycles stay collectable.
                _weakref.finalize(self, _python_destroy, self._lifetime)
                _roots.add(self)
        except BaseException:
            if not self.thisown:
                _python_destroy(self._lifetime)
            raise
    return initialize


def _tree_result(original):
    def lookup(self, *args):
        _check(self)
        result = original(self, *args)
        if result is not None:
            _register(result)
            if result is not _owner(self):
                result._tree_owner = _owner(self)
        return result
    return lookup


# Existing native draw contract: no events, tree/style/geometry mutation or
# deletion during drawing. Reject these at Python entry points before C++ access.
_draw_queries = frozenset((
    'parent', 'first_child', 'last_child', 'next_sibling', 'previous_sibling',
    'position', 'absolute_position', 'local_to_absolute', 'absolute_to_local',
    'size', 'width', 'height', 'area', 'content_width', 'content_height', 'ignore_layout',
    'scroll_x', 'scroll_y', 'scroll_extent', 'scroll_direction',
    'focusable', 'wrap', 'frozen', 'checked', 'draw_bounds', 'minimum', 'maximum', 'value', 'reversed', 'orientation', 'dragging',
    'step', 'digit_count', 'decimal_position', 'rollover',
    'mode', 'has_map', 'button_count', 'button_text', 'button_area', 'selected_button', 'textarea',
    'row_count', 'column_count', 'column_width', 'row_height', 'cell_value',
    'has_cell_control', 'selected_row', 'selected_column', 'cell_area', 'on_draw_cell',
    'one_line', 'password_mode', 'length', 'cursor_position',
    'options', 'option_count', 'selected', 'selected_text', 'is_open',
    'state', 'hidden', 'clickable', 'text', 'long_mode', 'text_size', 'on_draw',
    'direction', 'stop_count', 'stop',
    'valid', 'format', 'stride', 'pixels', 'line_height', 'ascender',
    'bounds', 'clip', 'fill', 'border', 'line', 'has_tasks'))


def _require_not_drawing():
    if _python_drawing():
        raise RuntimeError('mutation, events and destruction are forbidden during on_draw')


def _guard(original):
    def call(self, *args, **kwargs):
        _check(self)
        if original.__name__ not in _draw_queries:
            _require_not_drawing()
        # A focus callback may drop the last Python reference to its keyboard.
        keepalive = tuple(getattr(self, '_borrowers', ())) if isinstance(self, Group) else ()
        self._busy = getattr(self, '_busy', 0) + 1
        try:
            return original(self, *args, **kwargs)
        finally:
            self._busy -= 1
            _sweep()
    return call


# Generated method bodies stay unchanged. Guard the few included native classes.
_object_classes = tuple(c for c in tuple(globals().values())
                        if isinstance(c, type) and issubclass(c, Object))
_resource_classes = (Font, DrawBuffer, Display, Style, Group, KeyboardMap, Gradient)
if 'SdlWindow' in globals():
    _resource_classes += (SdlWindow, SdlPointerInput, KeyboardInput, SdlKeyboardInput, SdlEventLoop)

for _class in _object_classes + _resource_classes + (Layer,):
    for _name, _method in tuple(vars(_class).items()):
        if not _name.startswith('_') and isinstance(_method, _types.FunctionType):
            setattr(_class, _name, _guard(_method))
for _class in _object_classes:
    _class.__init__ = _tree_constructor(_class.__init__)
for _name in ('parent', 'first_child', 'last_child', 'next_sibling', 'previous_sibling'):
    setattr(Object, _name, _tree_result(getattr(Object, _name)))

Dropdown.list = _tree_result(Dropdown.list)


def _borrow(resource, borrower):
    _check(resource)
    if not hasattr(resource, '_borrowers'):
        resource._borrowers = _weakref.WeakSet()
    resource._borrowers.add(borrower)


def _has_borrowers(resource):
    borrows = getattr(resource, '_object_borrows', [])
    borrows[:] = [lifetime for lifetime in borrows if _python_alive(lifetime)]
    return bool(borrows) or any(getattr(b, 'this', None) is not None
                               for b in getattr(resource, '_borrowers', ()))


def _resource_constructor(original, dependency_names):
    def initialize(self, *args, **kwargs):
        _main_thread()
        _require_not_drawing()
        if hasattr(self, 'this'):
            raise RuntimeError('resource is already initialized')
        dependencies = tuple(args[i] if i < len(args) else kwargs.get(name)
                             for i, name in dependency_names)
        dependencies = tuple(d for d in dependencies if d is not None)
        for dependency in dependencies:
            _check(dependency)
        self._dependencies = dependencies
        # Register borrowers before native construction. Failed construction is
        # harmless: weak entries disappear with this uninitialized wrapper.
        for dependency in dependencies:
            _borrow(dependency, self)
        original(self, *args, **kwargs)
    return initialize


def _resource_destructor(native_destroy):
    def destroy(self):
        if getattr(self, 'this', None) is not None:
            native_destroy(self)
            self.this = None
        # Run the native destructor while borrowed resources are still retained.
        self._dependencies = ()
    return destroy


def _close(self):
    _main_thread()
    _require_not_drawing()
    if getattr(self, 'this', None) is None:
        return
    if (getattr(self, '_busy', 0) or _has_borrowers(self) or
            any(isinstance(dep, Group) and getattr(dep, '_busy', 0)
                for dep in getattr(self, '_dependencies', ()))):
        raise RuntimeError('resource is in use; close its borrowers first')
    self.__del__()


def _enter(self):
    _check(self)
    return self


def _exit(self, *_):
    self.close()


_dependencies = {Font: (), DrawBuffer: (), Style: (), Group: (), KeyboardMap: (), Gradient: (),
                 Display: ((0, 'root'), (1, 'buffer'), (2, 'output'))}
if 'SdlWindow' in globals():
    _dependencies.update({SdlWindow: (), SdlPointerInput: ((0, 'display'),), SdlKeyboardInput: ((0, 'group'),),
                          SdlEventLoop: ((0, 'window'), (1, 'input'), (2, 'keyboard'))})
for _class, _names in _dependencies.items():
    _class.__init__ = _resource_constructor(_class.__init__, _names)
    _class.__del__ = _resource_destructor(_class.__swig_destroy__)
    _class.close = _close
    _class.__enter__ = _enter
    _class.__exit__ = _exit


def _buffer_layout(original):
    def change(self, *args):
        _check(self)
        _require_not_drawing()
        if _has_borrowers(self):
            raise RuntimeError('cannot change buffer layout while borrowed')
        return original(self, *args)
    return change


for _name in ('allocate', 'reshape', 'reset'):
    setattr(DrawBuffer, _name, _buffer_layout(getattr(DrawBuffer, _name)))
DrawBuffer.pixels = _guard(_python_pixels)  # A bytes copy, never a dangling view.


def _resource_setter(original, resource_index=-1):
    def bind(self, *args):
        resource = args[resource_index]
        _check(self)
        _require_not_drawing()
        if resource is not None:
            _check(resource)
            owner = _owner(self)
            lifetime = self._lifetime
            if not hasattr(resource, '_object_borrows'):
                resource._object_borrows = []
            if not any(t is lifetime for t in resource._object_borrows):
                resource._object_borrows.append(lifetime)
            if not hasattr(owner, '_resources'):
                owner._resources = {}
            resources = owner._resources.setdefault(lifetime, [])
            # Conservative retention until this native Object dies. Binding via
            # an alias must keep resources alive even after that proxy disappears.
            if not any(r is resource for r in resources):
                resources.append(resource)
        return original(self, *args)
    return bind


Label.set_font = _resource_setter(Label.set_font)
Dropdown.set_font = _resource_setter(Dropdown.set_font)
Textarea.set_font = _resource_setter(Textarea.set_font)
Keyboard.set_font = _resource_setter(Keyboard.set_font)
Table.set_font = _resource_setter(Table.set_font)
Table.set_cell_font = _resource_setter(Table.set_cell_font)
Table.set_cell_gradient = _resource_setter(Table.set_cell_gradient)

_bind_gradient = _resource_setter(Object.set_gradient, 0)
_native_style_gradient = Style.set_gradient
_native_fill_gradient = FillDescriptor.set_gradient


def _set_gradient(self, gradient, selector=None):
    if selector is None:
        return _bind_gradient(self, gradient)
    return _bind_gradient(self, gradient, selector)


def _style_gradient(self, gradient):
    _check(self)
    _require_not_drawing()
    if gradient is not None:
        _check(gradient)
        _borrow(gradient, self)
        # Conservative retention until Style.close(), including failed setters.
        dependencies = getattr(self, '_dependencies', ())
        if not any(item is gradient for item in dependencies):
            self._dependencies = dependencies + (gradient,)
    return _native_style_gradient(self, gradient)


def _fill_gradient(self, gradient):
    _check(gradient)
    # The descriptor owns a copy; no borrower and no retention are necessary.
    return _native_fill_gradient(self, gradient)


Object.set_gradient = _set_gradient
Style.set_gradient = _style_gradient
FillDescriptor.set_gradient = _fill_gradient
Image.set_source = _resource_setter(Image.set_source)


_native_add_style = Object.add_style
_native_remove_style = Object.remove_style


def _add_style(self, style, selector=None):
    _check(self)
    _check(style)
    _require_not_drawing()
    if not isinstance(style, Style):
        raise TypeError('expected Style')
    if selector is None:
        selector = StyleSelector()
    owner = _owner(self)
    if not hasattr(owner, '_styles'):
        owner._styles = {}
    records = owner._styles.setdefault(self._lifetime, [])
    record = (style, selector.part, selector.state)
    added = record not in records
    if added:
        records.append(record)  # Retain before native code can borrow it.
    if not hasattr(style, '_object_borrows'):
        style._object_borrows = []
    if not any(t is self._lifetime for t in style._object_borrows):
        style._object_borrows.append(self._lifetime)
    try:
        if _native_add_style(self, style, selector):
            return True
    except BaseException:
        if added:
            records.remove(record)
        if not any(r[0] is style for r in records):
            style._object_borrows[:] = [t for t in style._object_borrows
                                       if t is not self._lifetime]
        raise
    if added:
        records.remove(record)
    if not any(r[0] is style for r in records):
        style._object_borrows[:] = [t for t in style._object_borrows
                                   if t is not self._lifetime]
    return False


def _remove_style(self, style=None, selector=None):
    _check(self)
    _require_not_drawing()
    if style is not None:
        _check(style)
    if selector is None:
        selector = StyleSelector()
        selector.part, selector.state = Part_Any, State_Any
    removed = _native_remove_style(self, style, selector)
    records = getattr(_owner(self), '_styles', {}).get(self._lifetime, [])
    old_styles = {record[0] for record in records}
    records[:] = [r for r in records if not (
        (style is None or r[0] is style) and
        (selector.part == Part_Any or r[1] == selector.part) and
        (selector.state == State_Any or r[2] == selector.state))]
    for previous in old_styles:
        if not any(r[0] is previous for r in records):
            previous._object_borrows[:] = [t for t in previous._object_borrows
                                          if t is not self._lifetime]
    return removed


Object.add_style = _add_style
Object.remove_style = _remove_style


class Event:
    """Borrowed callback view. All methods reject use after callback return."""
    def __init__(self, capsule, target):
        self._capsule = capsule
        self._target = target

    def code(self):
        _main_thread()
        return _python_event_code(self._capsule)

    def key(self):
        _main_thread()
        return _python_event_key(self._capsule)

    def target(self):
        _main_thread()
        return self._target if _python_event_has_target(self._capsule) else None

    def stop(self):
        _main_thread()
        _python_event_stop(self._capsule)

    def stopped(self):
        _main_thread()
        return _python_event_stopped(self._capsule)


def _same_handler(a, b):
    return a is b or (isinstance(a, _types.MethodType) and
                      isinstance(b, _types.MethodType) and
                      a.__self__ is b.__self__ and a.__func__ is b.__func__)


def _add_event_handler(self, code, callback):
    _check(self)
    _require_not_drawing()
    if not callable(callback):
        raise TypeError('event handler must be callable')
    root = _owner(self)
    if not hasattr(root, '_handlers'):
        root._handlers = []
    lifetime = self._lifetime
    for src, event_code, handler, bridge in root._handlers:
        if src is lifetime and event_code == code and _same_handler(handler, callback):
            return False

    def bridge(capsule):
        callback(Event(capsule, self))

    record = (lifetime, code, callback, bridge)
    root._handlers.append(record)  # Own context before native registration.
    try:
        if _python_add_handler(self, code, bridge):
            return True
    except BaseException:
        root._handlers.remove(record)
        raise
    root._handlers.remove(record)
    return False


def _remove_event_handler(self, code, callback):
    _check(self)
    _require_not_drawing()
    handlers = getattr(_owner(self), '_handlers', [])
    lifetime = self._lifetime
    for i, (src, event_code, handler, bridge) in enumerate(handlers):
        if src is lifetime and event_code == code and _same_handler(handler, callback):
            if not _python_remove_handler(self, code, bridge):
                return False
            del handlers[i]
            return True
    return False


def _destroy(self):
    _main_thread()
    _require_not_drawing()
    try:
        _python_destroy(self._lifetime)
    finally:
        _sweep()


Object._event_view = staticmethod(Event)
Object.destroy = _destroy
Object.add_event_handler = _add_event_handler
Object.remove_event_handler = _remove_event_handler
Object.send_event = _guard(_python_send_event)  # code only; no raw void* param.

del _class, _name, _method, _names


# Python-owned cell payloads use the native Table lifetime, shared by aliases.
# They are released at Python boundaries, never from a C++ destructor.
def _table_payloads(self):
    owner = _owner(self)
    if not hasattr(owner, '_table_data'):
        owner._table_data = {}
    return owner._table_data.setdefault(self._lifetime, {})


def _table_set_data(self, row, column, data):
    _check(self)
    _require_not_drawing()
    if not isinstance(row, int) or not isinstance(column, int):
        raise TypeError('cell coordinates must be integers')
    if row < 0 or column < 0 or row >= coord_max or column >= coord_max // 100:
        return False
    if not self.set_dimensions(max(self.row_count(), row + 1), max(self.column_count(), column + 1)):
        return False
    payloads = _table_payloads(self)
    old = payloads.get((row, column))  # Keep finalizers outside the update.
    payloads[(row, column)] = data
    self.invalidate()
    return True


def _table_get_data(self, row, column):
    _check(self)
    return getattr(_owner(self), '_table_data', {}).get(self._lifetime, {}).get((row, column))


def _table_resize(original):
    def resize(self, *args):
        result = original(self, *args)
        if result:
            payloads = getattr(_owner(self), '_table_data', {}).get(self._lifetime, {})
            rows, columns = self.row_count(), self.column_count()
            # Detach all removed payloads before running their finalizers.
            removed = [payloads.pop(key) for key in tuple(payloads)
                       if key[0] >= rows or key[1] >= columns]
        return result
    return resize


Table.set_cell_user_data = _table_set_data
Table.cell_user_data = _table_get_data
Table.set_dimensions = _table_resize(Table.set_dimensions)
Table.set_row_count = _table_resize(Table.set_row_count)
Table.set_column_count = _table_resize(Table.set_column_count)


_native_keyboard_set_map = Keyboard.set_map
_native_keyboard_textarea = Keyboard.textarea


def _keyboard_set_map(self, mode, mapping):
    _check(mapping)
    return _native_keyboard_set_map(self, mode, mapping)


def _keyboard_textarea(self):
    result = _native_keyboard_textarea(self)
    if result is None:
        return None
    _register(result)
    # A target can belong to a different Python-owned tree. Keep its actual root,
    # not the Keyboard's root. Native-only trees remain externally owned.
    ancestor = result
    while True:
        parent = _lacon.Object_parent(ancestor)
        if parent is None:
            break
        _register(parent)
        ancestor = parent
    for root in tuple(_roots):
        if int(root.this) == int(ancestor.this) and _python_alive(root._lifetime):
            if result is not root:
                result._tree_owner = root
            break
    return result


Keyboard.set_map = _keyboard_set_map
Keyboard.textarea = _keyboard_textarea
