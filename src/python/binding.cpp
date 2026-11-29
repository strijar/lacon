#include "binding.hpp"
#include <new>

namespace lacon {

static constexpr const char *lifetime_name = "lacon.Object.lifetime";

struct LifetimeState final : ObjectDestructionObserver {
    explicit LifetimeState(Object &object) noexcept
        : object(&object) {
    }

    void object_destroyed() noexcept override {
        _python_forget_director(object);
        object = nullptr; // No Python API, allocation or resource release here.
    }

    Object *object;
};

static LifetimeState *get_lifetime(PyObject *capsule) noexcept {
    if (!PyCapsule_IsValid(capsule, lifetime_name)) {
        PyErr_SetString(PyExc_ReferenceError, "invalid Object lifetime record");
        return nullptr;
    }

    return static_cast<LifetimeState *>(PyCapsule_GetPointer(capsule, lifetime_name));
}

static void release_lifetime(PyObject *capsule) noexcept {
    auto *state = static_cast<LifetimeState *>(PyCapsule_GetPointer(capsule, lifetime_name));

    if (state->object)
        state->object->unobserve_destruction(*state);
    delete state;
}

PyObject *_python_watch(Object &untracked) noexcept {
    auto *state = new (std::nothrow) LifetimeState(untracked);

    if (!state)
        return PyErr_NoMemory();

    PyObject *capsule = PyCapsule_New(state, lifetime_name, release_lifetime);

    if (!capsule) {
        delete state;
        return nullptr;
    }

    if (!untracked.observe_destruction(*state)) {
        Py_DECREF(capsule);
        PyErr_SetString(PyExc_RuntimeError, "Object already has a destruction observer");
        return nullptr;
    }

    return capsule;
}

bool _python_alive(PyObject *lifetime) noexcept {
    LifetimeState *state = get_lifetime(lifetime);

    return state && state->object;
}

void _python_destroy(PyObject *lifetime) noexcept {
    LifetimeState *state = get_lifetime(lifetime);

    if (state)
        delete state->object; // Notification clears the pointer; repeated delete is a no-op.
}

bool _python_require_alive(PyObject *proxy, const Object *native) noexcept {
    // Read the generated proxy's instance dictionary without invoking a user's
    // __getattribute__. The reserved lifetime attribute must not be overridden.

    PyObject *dict = PyObject_GenericGetDict(proxy, nullptr);

    if (!dict)
        return false;

    PyObject      *capsule = PyDict_GetItemString(dict, "_lifetime");
    LifetimeState *state = capsule ? get_lifetime(capsule) : nullptr;
    const bool     valid = state && state->object && state->object == native;

    Py_DECREF(dict);
    if (!valid)
        PyErr_SetString(PyExc_ReferenceError, "native Object has been destroyed or is untracked");
    return valid;
}

static constexpr const char *active_event = "lacon.Event.active";
static constexpr const char *expired_event = "lacon.Event.expired";

static Event *get_event(PyObject *capsule) noexcept {
    if (!PyCapsule_IsValid(capsule, active_event)) {
        PyErr_SetString(PyExc_ReferenceError, "Event is only valid during its callback");
        return nullptr;
    }

    return static_cast<Event *>(PyCapsule_GetPointer(capsule, active_event));
}

static unsigned              drawing_depth = 0;
static constexpr const char *active_layer = "lacon.Layer.active";

PythonCallbackScope::PythonCallbackScope(Event &event, PyObject *self) noexcept
    : self_(self) {
    Py_XINCREF(self_);
    if (PyErr_Occurred())
        return;
    capsule_ = PyCapsule_New(&event, active_event, nullptr);
    if (!capsule_)
        return;

    PyObject *factory = PyObject_GetAttrString(self_, "_event_view");

    if (factory) {
        view_ = PyObject_CallFunctionObjArgs(factory, capsule_, self_, nullptr);
        Py_DECREF(factory);
    }
}

PythonCallbackScope::PythonCallbackScope(Layer &layer, PyObject *self, PyObject *view) noexcept
    : self_(self), drawing_(true) {
    Py_XINCREF(self_);
    ++drawing_depth;
    if (!view || PyErr_Occurred())
        return;
    capsule_ = PyCapsule_New(&layer, active_layer, nullptr);
    if (!capsule_ || PyObject_SetAttrString(view, "_callback_scope", capsule_) < 0)
        return;
    view_ = view;
    Py_INCREF(view_);
}

PythonCallbackScope::~PythonCallbackScope() noexcept {
    if (capsule_)
        PyCapsule_SetName(capsule_, "lacon.Callback.expired");
    if (drawing_)
        --drawing_depth;
    Py_XDECREF(view_);
    Py_XDECREF(capsule_);
    Py_XDECREF(self_);
}

Event *_python_event_argument(PyObject *view) noexcept {
    PyObject *capsule = PyObject_GetAttrString(view, "_capsule");

    if (!capsule)
        return nullptr;

    Event *event = get_event(capsule);

    Py_DECREF(capsule);
    return event;
}

bool _python_require_layer(PyObject *view, const Layer *layer) noexcept {
    PyObject  *capsule = PyObject_GetAttrString(view, "_callback_scope");
    const bool valid = capsule && PyCapsule_IsValid(capsule, active_layer) &&
                       PyCapsule_GetPointer(capsule, active_layer) == layer;

    Py_XDECREF(capsule);
    if (!valid)
        PyErr_SetString(PyExc_ReferenceError, "Layer is only valid during on_draw");
    return valid;
}

bool _python_drawing() noexcept {
    return drawing_depth != 0;
}

static void dispatch(Event &event, void *context) noexcept {
    // An earlier callback in this poll may already have failed. Keep the original
    // exception and do not call more Python code until the wrapper returns it.

    if (PyErr_Occurred()) {
        event.stop();
        return;
    }

    auto     *callable = static_cast<PyObject *>(context);
    PyObject *capsule = PyCapsule_New(&event, active_event, nullptr);

    if (!capsule) {
        event.stop();
        return;
    }

    // Removing this registration from a nested callback may release its owner.
    Py_INCREF(callable);

    PyObject *result = PyObject_CallFunctionObjArgs(callable, capsule, nullptr);

    // Retained Python Event views must never dereference the stack after return.
    PyCapsule_SetName(capsule, expired_event);
    if (!result)
        event.stop();

    Py_XDECREF(result);
    Py_DECREF(capsule);
    Py_DECREF(callable);
}

bool _python_add_handler(Object &object, EventCode code, PyObject *callable) noexcept {
    if (!PyCallable_Check(callable)) {
        PyErr_SetString(PyExc_TypeError, "event handler must be callable");
        return false;
    }

    return object.add_event_handler(code, dispatch, callable);
}

bool _python_remove_handler(Object &object, EventCode code, PyObject *callable) noexcept {
    return object.remove_event_handler(code, dispatch, callable);
}

bool _python_send_event(Object &object, EventCode code) noexcept {
    return object.send_event(code);
}

uint32_t _python_event_key(PyObject *capsule) noexcept {
    Event *event = get_event(capsule);

    return event ? event->key() : 0;
}

uint32_t _python_event_code(PyObject *capsule) noexcept {
    Event *event = get_event(capsule);

    return event ? uint32_t(event->code()) : 0;
}

bool _python_event_has_target(PyObject *capsule) noexcept {
    Event *event = get_event(capsule);

    return event && event->target();
}

bool _python_event_stopped(PyObject *capsule) noexcept {
    Event *event = get_event(capsule);

    return event && event->stopped();
}

void _python_event_stop(PyObject *capsule) noexcept {
    Event *event = get_event(capsule);

    if (event)
        event->stop();
}

PyObject *_python_pixels(const DrawBuffer &buffer) noexcept {
    const size_t size = buffer.stride() * buffer.height();

    if (size > size_t(PY_SSIZE_T_MAX)) {
        PyErr_SetString(PyExc_OverflowError, "buffer is too large for Python bytes");
        return nullptr;
    }

    return PyBytes_FromStringAndSize(reinterpret_cast<const char *>(buffer.data()), Py_ssize_t(size));
}

} // namespace lacon
