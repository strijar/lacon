// LVGL pointer processing adaptation; provenance and MIT notice: pointer_input.cpp.
#ifndef LACON_INPUT_POINTER_INPUT_HPP
#define LACON_INPUT_POINTER_INPUT_HPP

#include "core/area.hpp"
#include "core/event.hpp"

namespace lacon {

class Object;
class Display;
class Group;
class KeyboardInput;

// One event-driven pointer per Display; no timer, queue or read-callback adapter.
// Drivers supply absolute display coordinates and the primary button state.
// Display must outlive this device. No allocations. One thread.

class PointerInput {
  public:
    explicit PointerInput(Display &display) noexcept;
    ~PointerInput() noexcept;
    PointerInput(const PointerInput &) = delete;
    PointerInput &operator=(const PointerInput &) = delete;
    PointerInput(PointerInput &&) = delete;
    PointerInput &operator=(PointerInput &&) = delete;

    // False if Display is invalid or already has a PointerInput.

    bool valid() const noexcept {
        return display_ != nullptr;
    }

    Point point() const noexcept {
        return point_;
    }

    bool scrolling() const noexcept {
        return scroll_object_ != nullptr;
    }

    static constexpr int32_t drag_limit = 10;

    bool pressed() const noexcept {
        return down_;
    }

    // False on invalid device/coordinates or recursive update of this device;
    // otherwise true, including cancellation caused by target destruction.
    // Each down sample sends Pressing. A fresh down sends Pressed first.
    // Release sends Released then Clicked only for the original, eligible press.
    // Drag starts at 10 pixels on the dominant axis; nearest scrollable ancestor
    // is captured until release, gets ScrollBegin/Scroll/ScrollEnd (null param).
    // During drag Pressed state is cleared and Clicked is suppressed; Released
    // still goes to the pressed object, even outside its bounds. No inertia.
    // Widgets with press lock retain the press outside their bounds; disabling,
    // hiding or cancel() ends it. Their scroll-chain hook controls ancestor capture.
    // Without press lock, sliding off sends PressLost; sliding back while held does not create a click.
    // Disabled objects occlude lower siblings but cannot receive Pressed/Clicked.
    // Visibility, geometry and eligibility are rechecked on every input sample.
    // Press/release Event::param() is this PointerInput, borrowed for the callback duration.
    // Object/ancestor deletion is allowed. Do not destroy the device, Display or
    // driver during update/cancel. Nested Object events remain fully supported.

    bool update(Point point, bool pressed) noexcept;

    // Wheel/trackpad pixels, positive moves content right/down (LVGL scroll_by).
    // Selects the nearest eligible ancestor that can move on the dominant axis.
    // Ignored during a held/cancelled press; false on error/reentry or callback deletion.

    bool wheel(Point point, int32_t dx, int32_t dy) noexcept;

    // Window leave/focus loss/application cancellation: PressLost, never Clicked.
    // May be called from a callback; aborts the current sample and waits for release.

    void cancel() noexcept;

  private:
    friend class Object;
    friend class KeyboardInput;
    static void          cancel_group(Group &group) noexcept;
    static void          object_deleted(Object *object) noexcept;
    static PointerInput *head_;
    static Object       *search(Object &object, Point point) noexcept;
    Object              *hit() const noexcept;
    bool                 retained() const noexcept;
    bool                 send(EventCode code) noexcept;
    void                 press(bool was_down) noexcept;
    void                 release() noexcept;
    bool                 drag(Point delta) noexcept;
    Object              *find_scroll(Object *start, int32_t dx, int32_t dy) const noexcept;
    void                 finish_scroll() noexcept;

    Display      *display_ = nullptr;
    PointerInput *next_ = nullptr;
    Object       *active_ = nullptr;
    Object       *scroll_object_ = nullptr;
    Point         press_origin_;
    bool          scroll_horizontal_ = false;
    Point         point_;
    bool          down_ = false;
    bool          click_eligible_ = false;
    bool          wait_release_ = false;
    bool          processing_ = false;
    bool          reset_query_ = false;
};

} // namespace lacon
#endif
