// LVGL Textarea adaptation; provenance and MIT notice: textarea.cpp.

#ifndef LACON_WIDGETS_TEXTAREA_HPP
#define LACON_WIDGETS_TEXTAREA_HPP

#include "core/object.hpp"
#include "draw/draw.hpp"
#include <cstddef>

namespace lacon {

// Owns editable UTF-8. Cursor positions count Unicode scalars, not bytes/graphemes.
// LTR/left aligned; no selection, clipboard, IME preedit or blink.
// Password is visual masking only; text() still returns the original plaintext.
// Text uses Main styles. Cursor covers the current character, expanded by its
// padding and border; rectangle/text styles belong to Part::Cursor (Width is ignored).

class Keyboard;

class Textarea : public Object {
  public:
    explicit Textarea(Object *parent = nullptr) noexcept;
    ~Textarea() noexcept override;

    bool focusable() const noexcept override {
        return true;
    }

    const char *text() const noexcept {
        return text_ ? text_ : "";
    }

    uint32_t length() const noexcept {
        return length_;
    }

    uint32_t cursor_position() const noexcept {
        return cursor_;
    }

    // Clamp to [0,length]; UINT32_MAX means end. Does not send ValueChanged.

    void set_cursor_position(uint32_t position) noexcept;
    bool set_font(const Font &font) noexcept; // Borrowed, as for Label.

    // Default true. Enabling one-line with existing newlines is rejected without
    // losing text; replace/clear it first. Mode changes do not emit ValueChanged.

    bool set_one_line(bool enabled) noexcept;
    bool one_line() const noexcept {
        return one_line_;
    }

    // Immediate '*' masking, including newline characters; one star per scalar.
    // Failure preserves the mode/text/cursor. No timed reveal or secure storage.

    bool set_password_mode(bool enabled) noexcept;
    bool password_mode() const noexcept {
        return password_;
    }

    // nullptr is empty. CR/LF are discarded for the one-line mode. Malformed
    // UTF-8 and other control characters are rejected. Multiline normalizes CR/CRLF to LF. Source may alias text().
    // Failure before committing preserves text/cursor. Successful changes emit
    // ValueChanged, including programmatic changes; no-op edits emit nothing.
    // False means rejection/allocation failure OR deletion in the callback.
    // Never access this after an edit returned false without knowing its lifetime.

    bool set_text(const char *text) noexcept;
    bool add_text(const char *text) noexcept;
    bool delete_char() noexcept;         // Backspace.
    bool delete_char_forward() noexcept; // Delete.

    void on_event(Event &event) noexcept override;
    bool on_draw(Layer &layer) const noexcept override;

  protected:
    // Numeric derivatives own their text; public editing/mode setters reject changes.

    virtual bool text_editable() const noexcept {
        return true;
    }

    bool set_text_silent(const char *text) noexcept;

  private:
    friend class Keyboard;
    Keyboard *keyboards_ = nullptr; // Non-owning intrusive bindings; no callbacks on detach.

    struct CursorGeometry {
        Point       position;
        std::size_t byte = 0;
        int32_t     width = 0;
    };

    bool        draw_cursor(Layer &layer, const TextDescriptor &text, const CursorGeometry &cursor, Point origin) const noexcept;
    bool        replace(uint32_t first, uint32_t last, const char *insert, bool notify = true) noexcept;
    std::size_t byte_position(uint32_t position) const noexcept;
    bool        descriptor(TextDescriptor &d) const noexcept;
    bool        geometry(TextDescriptor &d, Area &content, CursorGeometry &cursor, Point &offset) const noexcept;
    bool        locate(const TextDescriptor &d, int32_t width, CursorGeometry &cursor) const noexcept;
    bool        hit_position(const TextDescriptor &d, int32_t width, Point point, uint32_t &index) const noexcept;
    void        move_vertical(bool down) noexcept;
    bool        advance(const TextDescriptor &d, std::size_t &byte, int32_t &width) const noexcept;
    void        place_cursor(Point point) noexcept;

    // Text tasks borrow this UTF-8 scalar until rendering, just like text_/mask_.

    mutable char cursor_letter_[5] = {};
    char        *text_ = nullptr;
    char        *mask_ = nullptr;
    uint32_t     length_ = 0;
    uint32_t     cursor_ = 0;
    int32_t      preferred_x_ = -1;
    bool         one_line_ = true;
    bool         password_ = false;
};

} // namespace lacon

#endif
