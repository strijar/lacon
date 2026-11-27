// LVGL provenance and MIT notice: display.cpp.
#ifndef LACON_DISPLAY_DISPLAY_HPP
#define LACON_DISPLAY_DISPLAY_HPP

#include "draw/draw.hpp"

namespace lacon {

class Object;

// Synchronous direct-mode output. Buffer is the FULL framebuffer with its stride;
// area is an absolute inclusive dirty rectangle. Read/copy pixels before returning.
// false requests a retry. Do not retain references to area or modify the buffer.

using FlushCallback = bool (*)(const Area &area, const DrawBuffer &buffer, void *context);

class Display {
  public:
    // Borrow an unattached root (parent()==nullptr), buffer and callback context.
    // Root remains caller-owned; deleting it detaches it and invalidates the screen.
    // Buffer storage/configuration must remain alive and unchanged until destruction.
    // No allocation. Invalid buffer/root/callback => !valid(), no attachment.

    Display(Object &root, DrawBuffer &buffer, FlushCallback flush, void *context = nullptr) noexcept;
    ~Display() noexcept;
    Display(const Display &) = delete;
    Display &operator=(const Display &) = delete;
    Display(Display &&) = delete;
    Display &operator=(Display &&) = delete;

    bool valid() const noexcept {
        return !bounds_.empty();
    }

    Area bounds() const noexcept {
        return bounds_;
    }

    bool pending() const noexcept {
        return dirty_count_ != 0;
    }

    void invalidate() noexcept;                 // Full screen, also after shared Style mutation.
    bool invalidate(const Area &area) noexcept; // Clipped to screen; false if empty/outside.

    // Manual refresh, one thread, no timers. No dirty areas => no flush.
    // Rebuilds each dirty area over opaque black, through Layer/tasks/software draw.
    // Allocation/draw/flush failure => false and full screen pending for retry.
    // During drawing/flush do not mutate/delete objects, styles, this Display or
    // buffer. No nested refresh. Flush may invalidate for the NEXT refresh.

    bool refresh() noexcept;

  private:
    friend class Object;

    void detach_root() noexcept;
    bool draw_tree(const Object &object, Layer &layer, const Area &clip) noexcept;

    static constexpr unsigned dirty_capacity = 32;
    Object                   *root_ = nullptr;
    DrawBuffer               &buffer_;
    FlushCallback             flush_;
    void                     *context_;
    Area                      bounds_;
    Area                      dirty_[dirty_capacity];
    unsigned                  dirty_count_ = 0;
    bool                      refreshing_ = false;
};

} // namespace lacon
#endif // LACON_DISPLAY_DISPLAY_HPP
