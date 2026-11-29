// LVGL Dropdown adaptation; provenance and MIT notice: dropdown.cpp.

#ifndef LACON_WIDGETS_DROPDOWN_HPP
#define LACON_WIDGETS_DROPDOWN_HPP

#include "core/object.hpp"

namespace lacon {

class Font;
class DropdownList;

// Owns newline-separated UTF-8 options and the selected text. Empty/null input
// clears all options; otherwise empty lines are valid options. No wrapping.
// Requires a parent: the popup is a child of the tree root, as in LVGL.
// Close before moving/hiding the owner or ancestors, or changing text metrics.

class Dropdown : public Object {
  public:
    explicit Dropdown(Object *parent = nullptr) noexcept;
    ~Dropdown() noexcept override;

    bool focusable() const noexcept override {
        return true;
    }

    // Allocation failure preserves the previous options/selection/open state.
    // Programmatic setters close the popup and do not emit ValueChanged.

    bool        set_options(const char *options) noexcept;

    const char *options() const noexcept {
        return options_ ? options_ : "";
    }

    uint32_t option_count() const noexcept {
        return count_;
    }

    bool     set_selected(uint32_t index) noexcept;

    uint32_t selected() const noexcept {
        return selected_;
    }

    const char *selected_text() const noexcept {
        return selected_text_ ? selected_text_ : "";
    }

    bool set_font(const Font &font) noexcept; // Borrowed; must outlive this widget.

    // Lazily creates the root-owned popup; nullptr on allocation failure/no parent.
    // Borrowed, also deleted by Dropdown. Main/Selected/Scrollbar styles are public;
    // its internal Label, geometry and visibility are managed by Dropdown.

    Object *list() noexcept;
    bool    open() noexcept;  // False on missing font, invalid geometry or allocation failure.
    void    close() noexcept; // Cancel pending keyboard selection, silently.
    bool    is_open() const noexcept;

    // Arrows open/navigate; Enter confirms; Escape/Defocused cancel. Pointer
    // release selects unless scrolling. ValueChanged has null param; selected()
    // gives the result. Callbacks may delete the widget or its ancestors.

    void on_event(Event &event) noexcept override;
    bool on_draw(Layer &layer) const noexcept override;

  private:
    friend class DropdownList;

    void          select(uint32_t index) noexcept;
    void          accept(uint32_t index, bool pointer) noexcept;

    DropdownList *list_ = nullptr;
    char         *options_ = nullptr;
    char         *selected_text_ = nullptr;
    uint32_t      count_ = 0;
    uint32_t      selected_ = 0;
    uint32_t      original_ = 0;
};

} // namespace lacon

#endif
