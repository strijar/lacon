// Adapted from LVGL src/draw/lv_draw.h, lv_draw_rect.c, lv_draw_line.c.
// Provenance and MIT notice: draw.cpp.
#ifndef LACON_DRAW_DRAW_HPP
#define LACON_DRAW_DRAW_HPP

#include "draw_buffer.hpp"

namespace lacon {

struct FillDescriptor {
    Color   color;
    uint8_t opacity = 255;
};

struct LineDescriptor {
    Point   start;
    Point   end;
    Color   color;
    int32_t width = 1;
    uint8_t opacity = 255;
};

struct DrawTask;
class Layer;

// One synchronous software draw unit. Consumes tasks in submission order,
// releases each finished task, allocates nothing. False for an invalid layer.
// Destination must contain initialized pixels before translucent drawing.

bool render_software(Layer &layer) noexcept;

// LVGL layer: target buffer, absolute buffer bounds, clip and owned task list.
// Buffer and its external storage must outlive the layer. Do not reset, reshape,
// attach or allocate its buffer during the layer's lifetime. One thread.
// This stage supports independent layers, without child-layer compositing.

class Layer {
  public:
    // No allocation. origin maps pixel (0,0) to absolute coordinates.
    // valid() is false for an empty buffer, invalid bounds, or formats other
    // than RGB888, XRGB8888 and straight-alpha ARGB8888.

    explicit Layer(DrawBuffer &buffer, Point origin = {}) noexcept;
    ~Layer() noexcept;
    Layer(const Layer &) = delete;
    Layer &operator=(const Layer &) = delete;
    Layer(Layer &&) = delete;
    Layer &operator=(Layer &&) = delete;

    bool valid() const noexcept {
        return !bounds_.empty();
    }

    Area bounds() const noexcept {
        return bounds_;
    }

    Area clip() const noexcept {
        return clip_;
    }

    // Absolute inclusive coordinates, clipped to bounds. Empty clip is allowed.
    // Coordinates must lie in coord_min..coord_max; false leaves clip unchanged.

    bool set_clip(const Area &area) noexcept;

    // Each visible primitive allocates one task and copies its descriptor and clip.
    // False (invalid input or allocation failure) leaves the queue and pixels intact.
    // Empty/clipped primitives and opacity <= 2 succeed without adding a task.

    bool fill(const Area &area, const FillDescriptor &descriptor) noexcept;

    // Axis-aligned, solid lines only. Diagonals return false. Width 0 or equal
    // endpoints draw nothing. LVGL excludes the greater endpoint and biases even
    // widths toward the negative perpendicular direction. No rounded caps.

    bool line(const LineDescriptor &descriptor) noexcept;
    bool has_tasks() const noexcept {
        return head_ != nullptr;
    }

    void discard() noexcept; // Release pending tasks without drawing.

  private:
    friend bool render_software(Layer &layer) noexcept;
    void        append(DrawTask *task) noexcept;

    DrawBuffer &buffer_;
    Area        bounds_;
    Area        clip_;
    DrawTask   *head_ = nullptr;
    DrawTask   *tail_ = nullptr;
};

} // namespace lacon
#endif // LACON_DRAW_DRAW_HPP
