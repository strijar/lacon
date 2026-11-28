#include "binding.hpp"

namespace lacon {

static constexpr const char *active_event = "lacon.Event.active";
static constexpr const char *expired_event = "lacon.Event.expired";

static Event *get_event(PyObject *capsule) noexcept {
    if (!PyCapsule_IsValid(capsule, active_event)) {
        PyErr_SetString(PyExc_ReferenceError, "Event is only valid during its callback");
        return nullptr;
    }

    return static_cast<Event *>(PyCapsule_GetPointer(capsule, active_event));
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

uint32_t _python_event_code(PyObject *capsule) noexcept {
    Event *event = get_event(capsule);

    return event ? uint32_t(event->code()) : 0;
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
