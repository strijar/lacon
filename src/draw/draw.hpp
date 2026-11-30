// Adapted from LVGL src/draw/lv_draw.h, lv_draw_rect.c, lv_draw_line.c.
// Provenance and MIT notice: draw.cpp.
#ifndef LACON_DRAW_DRAW_HPP
#define LACON_DRAW_DRAW_HPP

#include "draw_buffer.hpp"
#include "core/gradient.hpp"
#include "font/font.hpp"

namespace lacon {

// Compile-time backend selection. RGB888 build supports RGB888/XRGB8888/ARGB8888;
// RGB565 build supports RGB565 only. Image source formats are independent.
ColorFormat render_target_format() noexcept; // Preferred target: XRGB8888 or RGB565.
bool        render_target_supported(ColorFormat format) noexcept;

struct FillDescriptor {
    Color    color;
    uint8_t  opacity = 255;
    int32_t  radius = 0;  // Clamped to half the shortest side, LVGL AA4 corners.
    Gradient gradient {}; // Copied into the task, including all stops.

    void set_gradient(const Gradient &value) noexcept {
        gradient = value;
    }

    Gradient get_gradient() const noexcept {
        return gradient;
    }
};

struct BorderDescriptor {
    Color      color;
    int32_t    width = 1;
    int32_t    radius = 0;
    uint8_t    opacity = 255;
    BorderSide sides = BorderSide::Full; // Any combination of Left/Right/Top/Bottom.
};

struct LineDescriptor {
    Point   start;
    Point   end;
    Color   color;
    int32_t width = 1;
    uint8_t opacity = 255;
};

// Borrowed text/font must remain unchanged and alive until render/discard.
// UTF-8, left-to-right. Nonnegative spacing; Auto alignment means Left.

struct TextDescriptor {
    const char *text = "";
    const Font *font = nullptr;
    Color       color;
    uint8_t     opacity = 255;
    int32_t     letter_space = 0;
    int32_t     line_space = 0;
    TextAlign   align = TextAlign::Left;
    bool        wrap = true;
};

// LVGL line measurement, including a final empty line after a newline.
// False on invalid parameters, FreeType failure or coordinate overflow;
// result unchanged. Empty text has width 0 and one font line of height.

bool measure_text(const TextDescriptor &descriptor, int32_t width, Size &result) noexcept;

// Borrowed buffer and pixels must remain alive and unchanged until render/discard.
// RGB888, XRGB8888 or straight-alpha ARGB8888; no scaling or conversion on load.

struct ImageDescriptor {
    const DrawBuffer *source = nullptr;
    uint8_t           opacity = 255;
};

struct DrawTask;
class Layer;

// One synchronous software draw unit. Consumes tasks in submission order,
// releases each finished task. Rounded masks and FreeType text may allocate.
// False on invalid layer or render failure; remaining tasks are discarded.
// Destination must contain initialized pixels before translucent drawing.

bool render_software(Layer &layer) noexcept;

// LVGL layer: target buffer, absolute buffer bounds, clip and owned task list.
// Buffer and its external storage must outlive the layer. Do not reset, reshape,
// attach or allocate its buffer during the layer's lifetime. One thread.
// This stage supports independent layers, without child-layer compositing.

class Layer {
  public:
    // No allocation. origin maps pixel (0,0) to absolute coordinates.
    // valid() is false for an empty buffer, invalid bounds, or formats not
    // supported by the selected render target backend.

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

    // Inward border, independently translucent. Radius and width >= 0.
    // Internal/reserved side bits are rejected. Rounded rendering allocates scratch
    // masks; failure discards pending tasks via render_software/Display retry.

    bool border(const Area &area, const BorderDescriptor &descriptor) noexcept;

    // Solid lines at any angle, LVGL coverage AA for diagonals. Width 0 or equal
    // endpoints draw nothing. Axis lines retain LVGL's excluded greater endpoint
    // and even-width bias. Diagonals use perpendicular, unrounded end masks.
    // Diagonal spans <= 65535 per axis and width <= 32767; the expanded raster
    // bounds must fit coord_min..coord_max. No rounded caps or dash pattern.
    // Diagonal rendering allocates one full raster-width mask row; false propagates to Display retry.

    bool line(const LineDescriptor &descriptor) noexcept;

    // Consecutive segments, one task; points and style are copied before return.
    // descriptor.start/end are ignored. count < 2 draws nothing; nullptr is only
    // valid with count == 0. Same validation/coverage as individual line calls,
    // no joins: overlapping translucent segments blend repeatedly, in order.
    // Invalid input/allocation failure leaves the queue unchanged. Each diagonal
    // still allocates its mask row during rendering. No borrowed array lifetime.

    bool polyline(const Point *points, size_t count, const LineDescriptor &descriptor) noexcept;

    // One text task; glyphs are rasterized synchronously during render_software.
    // FreeType may allocate during rendering. Failure propagates to Display retry.
    bool text(const Area &area, const TextDescriptor &descriptor) noexcept;

    // Draw at native size from an absolute top-left position. Source storage must
    // not overlap the destination (including separately attached buffer views).

    bool image(Point origin, const ImageDescriptor &descriptor) noexcept;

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
