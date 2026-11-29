// LVGL keypad adaptation; provenance and MIT notice: keyboard_input.cpp.
#ifndef LACON_INPUT_KEYBOARD_INPUT_HPP
#define LACON_INPUT_KEYBOARD_INPUT_HPP

#include "core/group.hpp"

namespace lacon {

// Base for event-driven hardware drivers. Derive and feed submit() for physical
// press/release/repeat. No queue, timer or allocation. Group outlives the device.
// One keyboard per group; callbacks must not destroy group/device during dispatch.

class KeyboardInput {
  public:
    virtual ~KeyboardInput() noexcept;

    KeyboardInput(const KeyboardInput &) = delete;
    KeyboardInput &operator=(const KeyboardInput &) = delete;

    bool           valid() const noexcept {
        return valid_;
    }

    void cancel() noexcept;

  protected:
    explicit KeyboardInput(Group &group) noexcept;

    // Repeated down samples repeat navigation/Key; Enter repeats Pressing only.

    bool submit(uint32_t key, bool down) noexcept;

    // Committed UTF-8 from a text-capable driver. Dispatches scalar Key events,
    // as LVGL SDL does. Invalid input is rejected before dispatch. Stops if the
    // original focus is deleted, removed, disabled, hidden or changed by a callback.
    // The caller keeps the input buffer alive and unchanged through all callbacks.

    bool submit_text(const char *text) noexcept;

  private:
    friend class Group;
    void     removed(Object &object) noexcept;
    bool     send(EventCode code) noexcept;
    Group   &group_;
    Object  *pressed_ = nullptr;
    uint32_t held_ = 0;
    bool     valid_ = false;
    bool     processing_ = false;
    bool     cancelled_ = false;
};

} // namespace lacon
#endif
