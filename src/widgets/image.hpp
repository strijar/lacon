// LVGL Image adaptation; provenance and MIT notice: image.cpp.
#ifndef LACON_WIDGETS_IMAGE_HPP
#define LACON_WIDGETS_IMAGE_HPP

#include "core/object.hpp"
#include "draw/draw_buffer.hpp"

namespace lacon {

// Native-size image centered in explicit Object geometry, clipped to its bounds.
// Nonclickable by default. No autosizing, transforms, tiling, recolor or decoding.

class Image : public Object {
  public:
    explicit Image(Object *parent = nullptr) noexcept;

    // Borrowed RGB888/XRGB8888/straight ARGB8888 buffer. nullptr clears the image.
    // False leaves the old source unchanged. Buffer/storage must outlive this
    // binding and pending draw tasks; do not reset/reshape/reallocate while bound.
    // Edit pixels between refreshes, then invalidate() every Image sharing them.

    bool              set_source(const DrawBuffer *source) noexcept;
    const DrawBuffer *source() const noexcept {
        return source_;
    }

  protected:
    bool on_draw(Layer &layer) const noexcept override;

  private:
    const DrawBuffer *source_ = nullptr;
};

} // namespace lacon
#endif
