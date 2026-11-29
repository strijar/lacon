// LVGL single-line Textarea adaptation; provenance and MIT notice: textarea.cpp.

#ifndef LACON_WIDGETS_TEXTAREA_HPP
#define LACON_WIDGETS_TEXTAREA_HPP

#include "core/object.hpp"
#include "draw/draw.hpp"
#include <cstddef>

namespace lacon {

// Owns editable UTF-8. Cursor positions count Unicode scalars, not bytes/graphemes.
// One line, LTR/left aligned; no selection, password, clipboard, IME preedit or blink.
// Text uses Main styles; the thin cursor uses Cursor Width (minimum 1) and rectangle styles.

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

    // nullptr is empty. CR/LF are discarded for the one-line mode. Malformed
    // UTF-8 and other control characters are rejected. Source may alias text().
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

  private:
    bool        replace(uint32_t first, uint32_t last, const char *insert) noexcept;
    std::size_t byte_position(uint32_t position) const noexcept;
    bool        descriptor(TextDescriptor &d) const noexcept;
    bool        geometry(TextDescriptor &d, Area &content, int32_t &cursor_x, int32_t &offset) const noexcept;
    bool        advance(const TextDescriptor &d, std::size_t &byte, int32_t &width) const noexcept;
    void        place_cursor(Point point) noexcept;

    char       *text_ = nullptr;
    uint32_t    length_ = 0;
    uint32_t    cursor_ = 0;
};

} // namespace lacon

#endif
