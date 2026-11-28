// Header-generated bindings plus Python-only ownership/callback policies.
%module lacon
%{
#include "core/object.hpp"
#include "font/font.hpp"
#include "widgets/button.hpp"
#include "widgets/label.hpp"
#include "widgets/image.hpp"
#include "draw/png.hpp"
#include "display/display.hpp"
#include "python/binding.hpp"
#ifdef LACON_PYTHON_SDL
#include "drivers/sdl_window.hpp"
#include "drivers/sdl_pointer_input.hpp"
#include "drivers/sdl_event_loop.hpp"
#endif
%}
%include <stdint.i>

// C++ callbacks keep Python exceptions pending; return them at the SWIG boundary.
// This uses the Python C API, not C++ exceptions or SWIG directors.
%exception {
    $action
    if (PyErr_Occurred()) SWIG_fail;
}
%typemap(in) PyObject * { $1 = $input; }
%typemap(out) PyObject * { $result = $1; }
%typemap(in) (const void *data, size_t size) (char *bytes, Py_ssize_t length) {
    if (PyBytes_AsStringAndSize($input, &bytes, &length) < 0) SWIG_fail;
    $1 = bytes;
    $2 = (size_t)length;
}
%newobject lacon::load_png;
%newobject lacon::decode_png;

// No raw pointers, shared styles, virtual Python overrides or native deletion API.
%ignore lacon::Area::difference;
%ignore lacon::Event;
%ignore lacon::Style;
%ignore lacon::StyleValue;
%ignore lacon::style_default_value;
%ignore lacon::Object::add_event_handler;
%ignore lacon::Object::remove_event_handler;
%ignore lacon::Object::send_event;
%ignore lacon::Object::add_style;
%ignore lacon::Object::remove_style;
%ignore lacon::Object::set_local_style(StyleProperty, const void *, StyleSelector);
%ignore lacon::Object::set_local_style(StyleProperty, const void *);
%ignore lacon::Object::get_local_style;
%ignore lacon::Object::find_style_value;
%ignore lacon::Object::style_value;
%ignore lacon::Object::display;
%ignore lacon::Glyph;
%ignore lacon::Font::glyph;
%ignore lacon::Image::source;
%ignore lacon::DrawBuffer::data;
%ignore lacon::DrawBuffer::pixel;
%ignore lacon::DrawBuffer::attach;
%nodefaultctor lacon::DisplayOutput;
%nodefaultctor lacon::EventLoop;
%ignore lacon::DisplayOutput::flush;
%ignore lacon::SdlWindow::flush;

%include "core/area.hpp"
%include "core/color.hpp"
%ignore lacon::operator|;
%ignore lacon::operator&;
%rename(None_) lacon::StylePropertyFlag::None;
%rename(None_) lacon::BorderSide::None;
%rename(None_) lacon::GradientDirection::None;
%rename(None_) lacon::TextDecoration::None;
%include "core/style.hpp"
%include "core/event.hpp"
// Parser-only substitute for ignored C++17 template<auto> adapters in SWIG 4.1.
#define auto int
%include "core/object.hpp"
#undef auto
%include "font/font.hpp"
%include "widgets/button.hpp"
%include "widgets/label.hpp"
%include "draw/draw_buffer.hpp"
%include "widgets/image.hpp"
%include "draw/png.hpp"
%include "display/display_output.hpp"
%include "display/display.hpp"
%include "python/binding.hpp"
#ifdef LACON_PYTHON_SDL
%include "core/event_loop.hpp"
%include "drivers/sdl_window.hpp"
%include "drivers/sdl_pointer_input.hpp"
%include "drivers/sdl_event_loop.hpp"
#endif

%pythoncode "python/runtime.py"
