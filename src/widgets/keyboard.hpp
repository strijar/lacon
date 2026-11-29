// LVGL Keyboard/Buttonmatrix adaptation; provenance and MIT notice: keyboard.cpp.
#ifndef LACON_WIDGETS_KEYBOARD_HPP
#define LACON_WIDGETS_KEYBOARD_HPP

#include "core/object.hpp"

namespace lacon {

class Font;
class Textarea;

enum class KeyboardMode : uint8_t { TextLower,
                                    TextUpper,
                                    Special,
                                    Number,
                                    User1,
                                    User2,
                                    User3,
                                    User4 };

enum class KeyboardAction : uint8_t { Text,
                                      Backspace,
                                      Delete,
                                      Left,
                                      Right,
                                      Enter,
                                      Ready,
                                      Cancel,
                                      ChangeMode,
                                      NextLayout,
                                      ToggleSign };

enum class KeyboardControl : uint8_t { None = 0,
                                       Hidden = 1,
                                       Disabled = 2,
                                       Checked = 4 };

constexpr KeyboardControl operator|(KeyboardControl a, KeyboardControl b) noexcept {
    return KeyboardControl(uint8_t(a) | uint8_t(b));
}

constexpr uint32_t keyboard_button_none = UINT32_MAX;

// Owned UTF-8 labels plus the LVGL row/width/control map. A small map builder,
// not an Object. set_map copies it; neither the builder nor its strings need
// outlive the Keyboard. Labels and actions are independent (no magic captions).

class KeyboardMap {
  public:
    KeyboardMap() noexcept = default;
    ~KeyboardMap() noexcept;
    KeyboardMap(const KeyboardMap &) = delete;
    KeyboardMap &operator=(const KeyboardMap &) = delete;

    // Width is 1..15 relative units as in LVGL; at most 1024 keys / 32 rows.
    // False leaves the map unchanged. Empty labels may be used as spacers.

    bool     add_key(const char *text, uint8_t width = 1, KeyboardAction action = KeyboardAction::Text, KeyboardMode target_mode = KeyboardMode::TextLower, KeyboardControl control = KeyboardControl::None) noexcept;
    bool     new_row() noexcept; // Rejects an empty row, including two consecutive calls.
    void     clear() noexcept;

    uint32_t button_count() const noexcept {
        return count_;
    }

  private:
    friend class Keyboard;

    struct Entry {
        const char     *text;
        uint8_t         row;
        uint8_t         width;
        KeyboardAction  action;
        KeyboardMode    mode;
        KeyboardControl control;
    };

    bool     copy_from(const KeyboardMap &other) noexcept;
    Entry   *entries_ = nullptr;
    uint32_t count_ = 0, capacity_ = 0;
    uint8_t  row_ = 0;
};

// One Object, compact maps, no child Button/Label per key. Main is the panel;
// Items styles draw keys; Checked marks function keys, Pressed the active key.
// No popovers, timers/repeat, RTL or encoder. Default English lower/upper,
// punctuation and numeric maps are shared immutable data, without allocation.

class Keyboard : public Object {
  public:
    explicit Keyboard(Object *parent = nullptr) noexcept;
    ~Keyboard() noexcept override;

    bool focusable() const noexcept override {
        return true;
    }

    // Non-owning target. Textarea destruction unlinks every attached Keyboard;
    // deleting either side or their ancestor from an event is supported. Binding
    // does not change Group focus. Pointer presses do not steal Textarea focus.

    void      set_textarea(Textarea *textarea) noexcept;

    Textarea *textarea() const noexcept {
        return textarea_;
    }

    bool         set_font(const Font &font) noexcept;
    bool         set_mode(KeyboardMode mode) noexcept; // Unconfigured user mode is rejected.

    KeyboardMode mode() const noexcept {
        return mode_;
    }

    bool set_map(KeyboardMode mode, const KeyboardMap &map) noexcept; // Atomic owned copy.
    bool reset_map(KeyboardMode mode) noexcept;                       // Restore default; active User falls back to TextLower.
    bool has_map(KeyboardMode mode) const noexcept;

    uint32_t    button_count() const noexcept;
    const char *button_text(uint32_t button) const noexcept; // Borrowed until map replacement.
    Area        button_area(uint32_t button) const noexcept; // Absolute; empty on invalid geometry.

    uint32_t    selected_button() const noexcept {
        return selected_;
    }

    bool set_selected_button(uint32_t button) noexcept; // None clears, disabled/hidden rejected.

    // Synchronous ValueChanged, then default action in on_event, then application
    // callbacks. Default action can send Textarea ValueChanged/Ready/Cancel and
    // Keyboard Ready/Cancel. No built-in hiding or focus transfer.
    // False on invalid key, rejected/failed edit or deletion of either target.
    // No access to this is safe after a callback that may have deleted it.
    // ValueChanged param is private activation state: dispatch via activate_button.

    bool activate_button(uint32_t button) noexcept;
    void on_event(Event &event) noexcept override;
    bool on_draw(Layer &layer) const noexcept override;

  protected:
    bool click_focusable() const noexcept override {
        return false;
    }

  private:
    friend class Textarea;
    struct Activation;
    const KeyboardMap::Entry *entries(uint32_t &count) const noexcept;
    bool                      enabled(uint32_t button) const noexcept;
    uint32_t                  hit(Point point) const noexcept;
    void                      navigate(uint32_t key) noexcept;
    void                      perform(Event &event, Activation &activation) noexcept;
    void                      detach_textarea() noexcept;

    KeyboardMap *maps_[8] {};
    KeyboardMode mode_ = KeyboardMode::TextLower;
    uint32_t     selected_ = keyboard_button_none;
    uint32_t     pressed_ = keyboard_button_none;
    bool         press_cancelled_ = false;
    Textarea    *textarea_ = nullptr;
    Keyboard    *target_previous_ = nullptr, *target_next_ = nullptr;
};

} // namespace lacon
#endif
