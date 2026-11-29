// Adapted from LVGL widgets/button/lv_button.c; MIT notice: button.cpp.
#ifndef LACON_WIDGETS_BUTTON_HPP
#define LACON_WIDGETS_BUTTON_HPP

#include "core/object.hpp"

namespace lacon {

// Clickable Object; input/state behavior is shared with Object as in LVGL.
// No hidden Label allocation, theme or layout. Add a child Label explicitly;
// geometry and Default/Pressed/Disabled styles are chosen by the application.
class Button : public Object {
  public:
    bool focusable() const noexcept override {
        return true;
    }

    explicit Button(Object *parent = nullptr) noexcept;
};

} // namespace lacon
#endif
