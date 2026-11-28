# Included by SWIG in lacon.py. Policies are shared by generated classes;
# widgets and their rendering remain the native header-generated implementation.
import threading as _threading
import types as _types
import weakref as _weakref


def _main_thread():
    if _threading.current_thread() is not _threading.main_thread():
        raise RuntimeError('Lacon Python API must run on the main thread')


def _check(self):
    _main_thread()
    if getattr(self, 'this', None) is None:
        raise ReferenceError('native resource is closed or uninitialized')


def _owner(obj):
    return getattr(obj, '_tree_owner', obj)


def _tree_constructor(original):
    def initialize(self, parent=None):
        _main_thread()
        if hasattr(self, 'this'):
            raise RuntimeError('Object is already initialized')
        if parent is not None:
            if not isinstance(parent, Object):
                raise TypeError('parent must be an Object or None')
            _check(parent)
        original(self, parent)
        if parent is not None:
            self.thisown = False
            self._tree_owner = _owner(parent)
    return initialize


def _tree_result(original):
    def lookup(self, *args):
        _check(self)
        result = original(self, *args)
        if result is not None:
            result._tree_owner = _owner(self)
        return result
    return lookup


def _guard(original):
    def call(self, *args, **kwargs):
        _check(self)
        self._busy = getattr(self, '_busy', 0) + 1
        try:
            return original(self, *args, **kwargs)
        finally:
            self._busy -= 1
    return call


# Generated method bodies stay unchanged. Guard the few included native classes.
_object_classes = tuple(c for c in tuple(globals().values())
                        if isinstance(c, type) and issubclass(c, Object))
_resource_classes = (Font, DrawBuffer, Display)
if 'SdlWindow' in globals():
    _resource_classes += (SdlWindow, SdlPointerInput, SdlEventLoop)

for _class in _object_classes + _resource_classes:
    for _name, _method in tuple(vars(_class).items()):
        if not _name.startswith('_') and isinstance(_method, _types.FunctionType):
            setattr(_class, _name, _guard(_method))
for _class in _object_classes:
    _class.__init__ = _tree_constructor(_class.__init__)
for _name in ('parent', 'first_child', 'last_child', 'next_sibling', 'previous_sibling'):
    setattr(Object, _name, _tree_result(getattr(Object, _name)))


def _borrow(resource, borrower):
    _check(resource)
    if not hasattr(resource, '_borrowers'):
        resource._borrowers = _weakref.WeakSet()
    resource._borrowers.add(borrower)


def _has_borrowers(resource):
    return any(getattr(b, 'this', None) is not None
               for b in getattr(resource, '_borrowers', ()))


def _resource_constructor(original, dependency_names):
    def initialize(self, *args, **kwargs):
        _main_thread()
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
    if getattr(self, 'this', None) is None:
        return
    if getattr(self, '_busy', 0) or _has_borrowers(self):
        raise RuntimeError('resource is in use; close its borrowers first')
    self.__del__()


def _enter(self):
    _check(self)
    return self


def _exit(self, *_):
    self.close()


_dependencies = {Font: (), DrawBuffer: (),
                 Display: ((0, 'root'), (1, 'buffer'), (2, 'output'))}
if 'SdlWindow' in globals():
    _dependencies.update({SdlWindow: (), SdlPointerInput: ((0, 'display'),),
                          SdlEventLoop: ((0, 'window'), (1, 'input'))})
for _class, _names in _dependencies.items():
    _class.__init__ = _resource_constructor(_class.__init__, _names)
    _class.__del__ = _resource_destructor(_class.__swig_destroy__)
    _class.close = _close
    _class.__enter__ = _enter
    _class.__exit__ = _exit


def _buffer_layout(original):
    def change(self, *args):
        _check(self)
        if _has_borrowers(self):
            raise RuntimeError('cannot change buffer layout while borrowed')
        return original(self, *args)
    return change


for _name in ('allocate', 'reshape', 'reset'):
    setattr(DrawBuffer, _name, _buffer_layout(getattr(DrawBuffer, _name)))
DrawBuffer.pixels = _guard(_python_pixels)  # A bytes copy, never a dangling view.


def _resource_setter(original):
    def bind(self, resource):
        _check(self)
        if resource is not None:
            owner = _owner(self)
            _borrow(resource, owner)
            if not hasattr(owner, '_resources'):
                owner._resources = []
            # Conservative retention until the whole tree is destroyed, even
            # after replacing a resource or binding through a temporary alias.
            if not any(r is resource for r in owner._resources):
                owner._resources.append(resource)
        return original(self, resource)
    return bind


Label.set_font = _resource_setter(Label.set_font)
Image.set_source = _resource_setter(Image.set_source)


class Event:
    """Borrowed callback view. All methods reject use after callback return."""
    def __init__(self, capsule, target):
        self._capsule = capsule
        self._target = target

    def code(self):
        _main_thread()
        return _python_event_code(self._capsule)

    def target(self):
        self.code()  # Validate the capsule before exposing the borrowed target.
        return self._target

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
    if not callable(callback):
        raise TypeError('event handler must be callable')
    root = _owner(self)
    if not hasattr(root, '_handlers'):
        root._handlers = []
    address = int(self.this)
    for src, event_code, handler, bridge in root._handlers:
        if src == address and event_code == code and _same_handler(handler, callback):
            return False

    def bridge(capsule):
        callback(Event(capsule, self))

    record = (address, code, callback, bridge)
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
    handlers = getattr(_owner(self), '_handlers', [])
    address = int(self.this)
    for i, (src, event_code, handler, bridge) in enumerate(handlers):
        if src == address and event_code == code and _same_handler(handler, callback):
            if not _python_remove_handler(self, code, bridge):
                return False
            del handlers[i]
            return True
    return False


Object.add_event_handler = _add_event_handler
Object.remove_event_handler = _remove_event_handler
Object.send_event = _guard(_python_send_event)  # code only; no raw void* param.

del _class, _name, _method, _names
