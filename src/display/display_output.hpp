#ifndef LACON_DISPLAY_DISPLAY_OUTPUT_HPP
#define LACON_DISPLAY_DISPLAY_OUTPUT_HPP

#include "draw/draw_buffer.hpp"

namespace lacon {

// Borrowed by Display: the output must outlive every Display using it.

class DisplayOutput {
  public:
    virtual ~DisplayOutput() noexcept = default;

    // Synchronous direct-mode output. Buffer is the FULL framebuffer with stride;
    // area is an absolute inclusive dirty rectangle. Read/copy before returning.
    // false requests a retry. Do not retain area or modify buffer. No exceptions.

    virtual bool flush(const Area &area, const DrawBuffer &buffer) noexcept = 0;
};

} // namespace lacon
#endif // LACON_DISPLAY_DISPLAY_OUTPUT_HPP
