// Header-generated bindings plus Python-only ownership/callback policies.
%module(directors="1") lacon
%feature("director") lacon::Object;
%feature("director") lacon::Button;
%feature("director") lacon::Label;
%feature("director") lacon::Image;
%feature("director") lacon::Slider;
%feature("director") lacon::Switch;
%feature("director") lacon::Dropdown;
%feature("director") lacon::Textarea;
%feature("director") lacon::Spinbox;
%feature("director") lacon::Table;
%feature("director") lacon::Keyboard;
%{
#include <new>
#include "core/object.hpp"
#include "core/group.hpp"
#include "font/font.hpp"
#include "widgets/button.hpp"
#include "widgets/label.hpp"
#include "widgets/image.hpp"
#include "widgets/slider.hpp"
#include "widgets/switch.hpp"
#include "widgets/dropdown.hpp"
#include "widgets/textarea.hpp"
#include "widgets/spinbox.hpp"
#include "widgets/table.hpp"
#include "widgets/keyboard.hpp"
#include "draw/png.hpp"
#include "display/display.hpp"
#include "python/binding.hpp"
#ifdef LACON_PYTHON_SDL
#include "drivers/sdl_window.hpp"
#include "drivers/sdl_pointer_input.hpp"
#include "drivers/sdl_keyboard_input.hpp"
#include "drivers/sdl_event_loop.hpp"
#endif
%}
%include <stdint.i>

// Only the extension catches C++ allocation failures. Core noexcept methods
// retain their bool/null contracts; Python exceptions never unwind through them.
%exception {
    try { $action }
    catch (const std::bad_alloc &) { PyErr_NoMemory(); SWIG_fail; }
    if (PyErr_Occurred()) SWIG_fail;
}
// Value-result copies are emitted OUTSIDE %exception's action by SWIG.
%typemap(out) SWIGTYPE {
    $1_ltype *copy = new (std::nothrow) $1_ltype($1);
    if (!copy) { PyErr_NoMemory(); SWIG_fail; }
    // Let the owning raw wrapper manage both copy and SWIG's module reference.
    // If shadow allocation fails, decref destroys the copy exactly once.
    PyObject *raw = SWIG_NewPointerObj(copy, $&descriptor,
                                     SWIG_POINTER_OWN | SWIG_POINTER_NOSHADOW);
    if (!raw) { delete copy; SWIG_fail; }
    $result = SWIG_Python_NewShadowInstance(
        static_cast<SwigPyClientData *>($&descriptor->clientdata), raw);
    Py_DECREF(raw);
    if (!$result) SWIG_fail;
}

// No protected-dispatch bookkeeping or cached bound methods: callback deletion
// must not cause any access to this after the Python call or hidden Python cycles.
%typemap(directorin, noblock=1) lacon::Event & {
    lacon::PythonCallbackScope scope($1, swig_get_self());
    if (!scope.view()) { $1.stop(); return; }
    $input = scope.view();
    Py_INCREF($input);
}
%typemap(in) lacon::Event & {
    $1 = lacon::_python_event_argument($input);
    if (!$1) SWIG_fail;
}
%feature("director:except") lacon::Object::on_event {
    if ($error) event.stop();
}
%typemap(directorin, noblock=1) lacon::Layer & {
    $input = SWIG_NewPointerObj(&$1, $descriptor(lacon::Layer *), 0);
    lacon::PythonCallbackScope scope($1, swig_get_self(), $input);
    if (!scope.view()) return false;
}
%feature("director:except") lacon::Object::on_draw {
    if ($error) return false;
}
%feature("director:except") lacon::Label::on_draw {
    if ($error) return false;
}
%feature("director:except") lacon::Keyboard::on_event {
    if ($error) event.stop();
}
%feature("director:except") lacon::Keyboard::on_draw {
    if ($error) return false;
}
%feature("director:except") lacon::Table::on_event {
    if ($error) event.stop();
}
%feature("director:except") lacon::Table::on_draw {
    if ($error) return false;
}
%feature("director:except") lacon::Table::on_draw_cell {
    if ($error) return false;
}
// Cell bounds cross the callback boundary by value, never as a stack view.
%typemap(directorin) lacon::Area {
    lacon::Area *copy = new (std::nothrow) lacon::Area($1);
    if (!copy) { PyErr_NoMemory(); return false; }
    $input = SWIG_NewPointerObj(copy, $descriptor(lacon::Area *), SWIG_POINTER_OWN);
    if (!$input) return false;
}
%feature("director:except") lacon::Spinbox::on_event {
    if ($error) event.stop();
}
%feature("director:except") lacon::Textarea::on_event {
    if ($error) event.stop();
}
%feature("director:except") lacon::Textarea::on_draw {
    if ($error) return false;
}
%feature("director:except") lacon::Dropdown::on_event {
    if ($error) event.stop();
}
%feature("director:except") lacon::Dropdown::on_draw {
    if ($error) return false;
}
%feature("director:except") lacon::Switch::on_event {
    if ($error) event.stop();
}
%feature("director:except") lacon::Switch::on_draw {
    if ($error) return false;
}
%feature("director:except") lacon::Slider::on_event {
    if ($error) event.stop();
}
%feature("director:except") lacon::Slider::on_draw {
    if ($error) return false;
}
%feature("director:except") lacon::Image::on_draw {
    if ($error) return false;
}
%typemap(directorout) bool {
    if (!PyBool_Check($input)) {
        PyErr_SetString(PyExc_TypeError, "on_draw must return bool");
        return false;
    }
    $result = ($input == Py_True);
}
%typemap(in) lacon::Layer & (PyObject *layer_proxy) {
    layer_proxy = $input;
    void *pointer = nullptr;
    int converted = SWIG_ConvertPtr($input, &pointer, $descriptor(lacon::Layer *), 0);
    if (!SWIG_IsOK(converted) || !pointer) SWIG_exception_fail(SWIG_TypeError, "expected Layer");
    $1 = static_cast<lacon::Layer *>(pointer);
}
%typemap(check) lacon::Layer & {
    if (!lacon::_python_require_layer(layer_proxy$argnum, $1)) SWIG_fail;
}
%typemap(in) lacon::Layer * (PyObject *layer_proxy) {
    layer_proxy = $input;
    void *pointer = nullptr;
    int converted = SWIG_ConvertPtr($input, &pointer, $descriptor(lacon::Layer *), 0);
    if (!SWIG_IsOK(converted) || !pointer) SWIG_exception_fail(SWIG_TypeError, "expected Layer");
    $1 = static_cast<lacon::Layer *>(pointer);
}
%typemap(check) lacon::Layer * {
    if (!lacon::_python_require_layer(layer_proxy$argnum, $1)) SWIG_fail;
}
// SWIG's no-RTTI registry needs explicit erasure on native destruction. The
// lifetime observer handles ordinary deletion, including deletion from C++.
%insert("wrapper") %{
extern "C++" {
void lacon::_python_forget_director(const lacon::Object *object) noexcept {
    Swig::get_rtdir_map().erase(const_cast<lacon::Object *>(object));
}
}
%}
// Also cover failed Python construction before a lifetime observer was attached.
%exception lacon::Object::~Object() { lacon::_python_forget_director(arg1); $action }
%exception lacon::Button::~Button() { lacon::_python_forget_director(arg1); $action }
%exception lacon::Label::~Label() { lacon::_python_forget_director(arg1); $action }
%exception lacon::Keyboard::~Keyboard() { lacon::_python_forget_director(arg1); $action }
%exception lacon::Table::~Table() { lacon::_python_forget_director(arg1); $action }
%exception lacon::Spinbox::~Spinbox() { lacon::_python_forget_director(arg1); $action }
%exception lacon::Textarea::~Textarea() { lacon::_python_forget_director(arg1); $action }
%exception lacon::Dropdown::~Dropdown() { lacon::_python_forget_director(arg1); $action }
%exception lacon::Switch::~Switch() { lacon::_python_forget_director(arg1); $action }
%exception lacon::Slider::~Slider() { lacon::_python_forget_director(arg1); $action }
%exception lacon::Image::~Image() { lacon::_python_forget_director(arg1); $action }

%ignore lacon::PythonCallbackScope;
%ignore lacon::_python_event_argument;
%ignore lacon::_python_require_layer;
%ignore lacon::_python_forget_director;
// Borrow Python's cached UTF-8 for the duration of the call. SWIG's default
// string converter allocates new char[] before %exception can catch bad_alloc.
%typemap(in) const char * {
    if ($input == Py_None) $1 = nullptr;
    else {
        Py_ssize_t length = 0;
        const char *utf8 = PyUnicode_AsUTF8AndSize($input, &length);
        if (!utf8) SWIG_fail;
        if (memchr(utf8, 0, size_t(length)))
            SWIG_exception_fail(SWIG_ValueError, "embedded NUL in string");
        $1 = const_cast<char *>(utf8);
    }
}
%typemap(freearg) const char * "";
%typemap(typecheck, precedence=SWIG_TYPECHECK_STRING) const char * {
    $1 = ($input == Py_None || PyUnicode_Check($input));
}
%typemap(in) PyObject * { $1 = $input; }
%typemap(out) PyObject * { $result = $1; }
%typemap(in) (const void *data, size_t size) (char *bytes, Py_ssize_t length) {
    if (PyBytes_AsStringAndSize($input, &bytes, &length) < 0) SWIG_fail;
    $1 = bytes;
    $2 = (size_t)length;
}
// Check Object arguments after ALL input conversion, before any native access.
// Keep the original Python proxy in a local because check typemaps operate on
// converted arguments. One rule is applied to all exported Object subclasses.
%define OBJECT_POINTER(TYPE)
%typemap(in) TYPE * (PyObject *object_proxy) {
    object_proxy = $input;
    void *pointer = nullptr;
    int converted = SWIG_ConvertPtr($input, &pointer, $descriptor(TYPE *), $disown);
    if (!SWIG_IsOK(converted)) SWIG_exception_fail(SWIG_TypeError, "expected Object pointer");
    $1 = static_cast<TYPE *>(pointer);
}
%typemap(check) TYPE * {
    // SWIG's internal owning-pointer finalizer has no Python proxy. Successful
    // Object registration disowns it; only failed construction can reach it.
    if ($1 && strncmp("$symname", "delete_", 7) != 0 &&
        !lacon::_python_require_alive(object_proxy$argnum, $1)) SWIG_fail;
}
%enddef
OBJECT_POINTER(lacon::Object)
OBJECT_POINTER(lacon::Button)
OBJECT_POINTER(lacon::Label)
OBJECT_POINTER(lacon::Image)
OBJECT_POINTER(lacon::Slider)
OBJECT_POINTER(lacon::Switch)
OBJECT_POINTER(lacon::Dropdown)
OBJECT_POINTER(lacon::Textarea)
OBJECT_POINTER(lacon::Spinbox)
OBJECT_POINTER(lacon::Table)
OBJECT_POINTER(lacon::Keyboard)
%typemap(in) lacon::Object & (PyObject *object_proxy) {
    object_proxy = $input;
    void *pointer = nullptr;
    int converted = SWIG_ConvertPtr($input, &pointer, $descriptor(lacon::Object *), 0);
    if (!SWIG_IsOK(converted) || !pointer) SWIG_exception_fail(SWIG_TypeError, "expected Object reference");
    $1 = static_cast<lacon::Object *>(pointer);
}
%typemap(check) lacon::Object & {
    if (!lacon::_python_require_alive(object_proxy$argnum, $1)) SWIG_fail;
}
// Only the private registration bridge accepts a fresh, not-yet-tracked object.
%typemap(check) lacon::Object &untracked "";
%ignore lacon::_python_require_alive;
%ignore lacon::ObjectDestructionObserver;
%ignore lacon::Object::group;
%ignore lacon::Group::focused;
%ignore lacon::KeyboardInput::submit;
%nodefaultctor lacon::KeyboardInput;
%feature("nodirector") lacon::Object::focusable;
%feature("nodirector") lacon::Button::focusable;
%feature("nodirector") lacon::Slider::focusable;
%feature("nodirector") lacon::Switch::focusable;
%feature("nodirector") lacon::Dropdown::focusable;
%feature("nodirector") lacon::Textarea::focusable;
%ignore lacon::Object::draw_part;
%ignore lacon::Object::style_value_for_state;
%ignore lacon::Object::scroll_content_size;
%ignore lacon::Object::scroll_dispatching;
%ignore lacon::Table::scroll_content_size;
%ignore lacon::Table::measure_content;
%feature("nodirector") lacon::Table::focusable;
%ignore lacon::Table::set_cell_user_data;
%ignore lacon::Table::cell_user_data;
%ignore lacon::Table::cell_style_value;
%ignore lacon::Table::set_cell_style(uint32_t, uint32_t, StyleProperty, const void *);
%rename(None_) lacon::TableCellControl::None;
%ignore lacon::Switch::extra_draw_size;
%ignore lacon::Switch::press_locked;
%ignore lacon::Object::extra_draw_size;
%ignore lacon::Object::press_locked;
%ignore lacon::Object::click_focusable;
%ignore lacon::Keyboard::click_focusable;
%feature("nodirector") lacon::Keyboard::focusable;
%rename(None_) lacon::KeyboardControl::None;
%ignore lacon::Object::scroll_chain_direction;
%ignore lacon::Slider::extra_draw_size;
%ignore lacon::Slider::press_locked;
%ignore lacon::Slider::scroll_chain_direction;
%ignore lacon::Object::measure_content;
%ignore lacon::Object::content_space;
%ignore lacon::Label::measure_content;
%ignore lacon::Image::measure_content;
%ignore lacon::Object::observe_destruction;
%ignore lacon::Object::unobserve_destruction;

%newobject lacon::load_png;
%newobject lacon::decode_png;

// Raw pointers and pointer-valued styles are deliberately not exported.
%ignore lacon::Area::difference;
%ignore lacon::Event;
%ignore lacon::Style::set(StyleProperty, const void *);
%ignore lacon::Style::get;
%ignore lacon::StyleValue;
%ignore lacon::style_default_value;
%ignore lacon::Object::add_event_handler;
%ignore lacon::Object::remove_event_handler;
%ignore lacon::Object::send_event;
%ignore lacon::Object::set_local_style(StyleProperty, const void *, StyleSelector);
%ignore lacon::Object::set_local_style(StyleProperty, const void *);
%ignore lacon::Object::get_local_style;
%ignore lacon::Object::find_style_value;
%ignore lacon::Object::style_value;
// Grid descriptors borrow native arrays; raw-pointer policy also applies here.
%ignore lacon::Object::set_grid_template;
%ignore lacon::Object::display;
%ignore lacon::Glyph;
%ignore lacon::Font::glyph;
// Compiled bitmap tables have borrowed native pointers; not a Python API.
%ignore lacon::Font::Font(const BitmapFontData &);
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
%rename(None_) lacon::Layout::None;
%rename(None_) lacon::ScrollDirection::None;
%rename(None_) lacon::BorderSide::None;
%rename(None_) lacon::GradientDirection::None;
%rename(None_) lacon::TextDecoration::None;
%include "core/style.hpp"
%include "core/gradient.hpp"
%include "core/event.hpp"
// Parser-only substitute for ignored C++17 template<auto> adapters in SWIG 4.1.
#define auto int
%include "core/object.hpp"
#undef auto
%include "core/group.hpp"
%include "font/font.hpp"
%include "widgets/button.hpp"
%include "widgets/label.hpp"
%include "draw/draw_buffer.hpp"
%include "widgets/image.hpp"
%include "widgets/slider.hpp"
%include "widgets/switch.hpp"
%include "widgets/dropdown.hpp"
%ignore lacon::Textarea::text_editable;
%ignore lacon::Textarea::set_text_silent;
%ignore lacon::Spinbox::text_editable;
%include "widgets/textarea.hpp"
%include "widgets/spinbox.hpp"
// A callback-scoped Layer supports primitives whose tasks own all their data.
// Text/image tasks borrow resources beyond on_draw, so are not exposed here.
%ignore lacon::FillDescriptor::gradient; // Use copying set_gradient/get_gradient.
%ignore lacon::TextDescriptor;
%ignore lacon::ImageDescriptor;
%ignore lacon::measure_text;
%ignore lacon::render_software;
%ignore lacon::Layer::Layer;
%ignore lacon::Layer::~Layer;
%ignore lacon::Layer::set_clip;
%ignore lacon::Layer::discard;
%ignore lacon::Layer::text;
%ignore lacon::Layer::image;
// Raw point arrays are not exposed without a Python sequence adapter.
%ignore lacon::Layer::polyline;
%include "draw/draw.hpp"
%include "widgets/table.hpp"
%include "widgets/keyboard.hpp"
%include "draw/png.hpp"
%include "display/display_output.hpp"
%include "display/display.hpp"
%include "python/binding.hpp"
#ifdef LACON_PYTHON_SDL
%include "core/event_loop.hpp"
%include "drivers/sdl_window.hpp"
%include "drivers/sdl_pointer_input.hpp"
%include "input/keyboard_input.hpp"
%include "drivers/sdl_keyboard_input.hpp"
%include "drivers/sdl_event_loop.hpp"
#endif

%pythoncode "python/runtime.py"
