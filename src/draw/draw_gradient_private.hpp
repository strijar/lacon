// LVGL gradient setup and scanline state. MIT notice: draw_gradient.cpp.
#ifndef LACON_DRAW_GRADIENT_PRIVATE_HPP
#define LACON_DRAW_GRADIENT_PRIVATE_HPP

#include "core/gradient.hpp"

namespace lacon {

// Stack state; the descriptor stays alive for the entire render operation.
// Setup validates without allocating. The LUT is filled only during rendering.

struct GradientState {
    bool init(const Gradient &gradient, Size size) noexcept;
    void prepare() noexcept;
    void row(int32_t x, int32_t y, int32_t width, Color32 *colors) const noexcept;

  private:
    Color32         calculate(int32_t range, int32_t position) const noexcept;
    uint8_t         extend(int64_t position) const noexcept;

    const Gradient *gradient = nullptr;
    Size            size;
    Color32         colors[256];
    Point           start;
    Area            radial_clip;
    bool            clipped = false;
    int64_t         a = 0, b = 0, c = 0;
    int64_t         r0 = 0, a4 = 0, bpx = 0, bpy = 0, bc = 0, inv_a4 = 0, inv_dr = 0;
    int32_t         alpha = 0, inv_angle = 0;
};

} // namespace lacon
#endif // LACON_DRAW_GRADIENT_PRIVATE_HPP
