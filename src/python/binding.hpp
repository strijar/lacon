// Python-only glue. No Python dependencies in the Lacon core.
#ifndef LACON_PYTHON_BINDING_HPP
#define LACON_PYTHON_BINDING_HPP

#include <Python.h>
#include "core/object.hpp"
#include "draw/draw_buffer.hpp"

namespace lacon {

// One capsule per observed native Object, shared by all Python aliases.
// Observer notification never touches Python; capsules own the service state.

PyObject *_python_watch(Object &untracked) noexcept;
bool      _python_alive(PyObject *lifetime) noexcept;
void      _python_destroy(PyObject *lifetime) noexcept;

// Used by generated argument checks; compares pointers without dereferencing them.

bool _python_require_alive(PyObject *proxy, const Object *native) noexcept;
bool _python_event_has_target(PyObject *capsule) noexcept;

// Callable is borrowed from the Python root's registration list. All entry
// points run on the Python main thread with the GIL held; no native threads.

bool      _python_add_handler(Object &object, EventCode code, PyObject *callable) noexcept;
bool      _python_remove_handler(Object &object, EventCode code, PyObject *callable) noexcept;
bool      _python_send_event(Object &object, EventCode code) noexcept;
uint32_t  _python_event_code(PyObject *capsule) noexcept;
bool      _python_event_stopped(PyObject *capsule) noexcept;
void      _python_event_stop(PyObject *capsule) noexcept;
PyObject *_python_pixels(const DrawBuffer &buffer) noexcept;

} // namespace lacon
#endif
