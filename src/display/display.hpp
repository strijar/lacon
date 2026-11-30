// LVGL provenance and MIT notice: display.cpp.
#ifndef LACON_DISPLAY_DISPLAY_HPP
#define LACON_DISPLAY_DISPLAY_HPP

#include "draw/draw.hpp"
#include "display_output.hpp"

namespace lacon {

class Object;

class Display {
  public:
    // Borrow an unattached root (parent()==nullptr), buffer and typed output.
    // Output must outlive Display; no ownership transfer.
    // Root remains caller-owned; deleting it detaches it and invalidates the screen.
    // Buffer storage/configuration must remain alive and unchanged until destruction.
    // No allocation. Invalid buffer/root => !valid(), no attachment.

    Display(Object &root, DrawBuffer &buffer, DisplayOutput &output) noexcept;

    // Partial mode: independent screen size. Reuses storage as tightly packed
    // horizontal strips, sized by capacity / (dirty width * bytes_per_pixel).
    // Capacity must hold at least one full screen row; no horizontal tiling.
    // The supplied DrawBuffer metadata stays unchanged; pixels are scratch only.
    // on_draw may run several times per refresh and must not mutate scene state.

    Display(Object &root, DrawBuffer &buffer, DisplayOutput &output, Size screen_size) noexcept;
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

    bool partial() const noexcept {
        return partial_;
    }

    bool pending() const noexcept; // Dirty pixels or pending layout.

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
    friend class PointerInput;

    void attach_root(Object &root) noexcept;
    bool render_area(const Area &area, DrawBuffer &buffer, Point origin) noexcept;
    void detach_root() noexcept;
    bool draw_tree(const Object &object, Layer &layer, const Area &clip) noexcept;

    static constexpr unsigned dirty_capacity = 32;
    Object                   *root_ = nullptr;
    DrawBuffer               &buffer_;
    DisplayOutput            &output_;
    Area                      bounds_;
    Area                      dirty_[dirty_capacity];
    unsigned                  dirty_count_ = 0;
    bool                      refreshing_ = false;
    bool                      partial_ = false;
};

} // namespace lacon
#endif // LACON_DISPLAY_DISPLAY_HPP
