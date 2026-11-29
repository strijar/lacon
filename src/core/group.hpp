// Adapted from LVGL core/lv_group.c; provenance and MIT notice: group.cpp.
#ifndef LACON_CORE_GROUP_HPP
#define LACON_CORE_GROUP_HPP

#include "event.hpp"

namespace lacon {

class Object;
class KeyboardInput;

// Ordered, non-owning focus group. One group per Object; no allocation.
// Group must outlive its keyboard. Objects may be deleted in callbacks; do not
// destroy the group/keyboard in callbacks. No events from destructors/remove().
// Removed focus is restored on the next navigation/key operation. Recursive focus
// changes are rejected; callbacks may remove/delete members or send nested events.

class Group {
  public:
    Group() noexcept = default;
    ~Group() noexcept;
    Group(const Group &) = delete;
    Group  &operator=(const Group &) = delete;
    bool    add(Object &object) noexcept;
    bool    remove(Object &object) noexcept;
    void    clear() noexcept;

    Object *focused() const noexcept {
        return focused_;
    }

    bool focus(Object &object, bool keyboard = true) noexcept;
    bool focus_next() noexcept;
    bool focus_previous() noexcept;

    void set_wrap(bool wrap) noexcept {
        wrap_ = wrap;
    }

    bool wrap() const noexcept {
        return wrap_;
    }

    void set_frozen(bool frozen) noexcept {
        frozen_ = frozen;
    }

    bool frozen() const noexcept {
        return frozen_;
    }

    // KEY param is a borrowed uint32_t. False on no eligible focus or deletion.

    bool send_key(uint32_t key) noexcept;

  private:
    friend class Object;
    friend class KeyboardInput;
    static bool    eligible(const Object *object) noexcept;
    bool           step(bool previous) noexcept;
    bool           ensure_focus() noexcept;
    bool           reveal() noexcept;
    Object        *first_ = nullptr;
    Object        *last_ = nullptr;
    Object        *focused_ = nullptr;
    Object        *pending_ = nullptr;
    KeyboardInput *keyboard_ = nullptr;
    bool           wrap_ = true;
    bool           frozen_ = false;
    bool           changing_ = false;
};

} // namespace lacon
#endif
