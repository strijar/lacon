#ifndef LACON_DISPLAY_DISPLAY_OUTPUT_HPP
#define LACON_DISPLAY_DISPLAY_OUTPUT_HPP

#include "draw/draw_buffer.hpp"

namespace lacon {

// Borrowed by Display: the output must outlive every Display using it.

class DisplayOutput {
  public:
    virtual ~DisplayOutput() noexcept = default;

    // Synchronous output: area is the inclusive screen rectangle to transfer.
    // buffer_origin is the screen coordinate of buffer pixel (0,0). Read area
    // from buffer.pixel(area.x1-origin.x, area.y1-origin.y), honoring stride.
    // Direct: full framebuffer, origin (0,0). Partial: strip, origin=area top-left.
    // Consume/copy before returning: partial storage is reused by the next flush.
    // Do not retain either reference. false requests full-screen retry.

    virtual bool flush(const Area &area, const DrawBuffer &buffer, Point buffer_origin = {}) noexcept = 0;
};

} // namespace lacon
#endif // LACON_DISPLAY_DISPLAY_OUTPUT_HPP
