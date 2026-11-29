// Internal text iteration; LVGL provenance and MIT notice: draw_label.cpp.
#ifndef LACON_DRAW_LABEL_PRIVATE_HPP
#define LACON_DRAW_LABEL_PRIVATE_HPP

#include "draw.hpp"
#include <cstddef>

namespace lacon {

// Advances at least one byte for malformed input, like lv_text_utf8_next.

uint32_t text_next(const char *text, std::size_t &offset) noexcept;

struct TextLine {
    std::size_t length = 0; // Includes newline or skipped wrap spaces.
    int32_t     width = 0;
};

bool text_line(const TextDescriptor &descriptor, const char *text, int32_t width, TextLine &line) noexcept;
bool text_descriptor_valid(const TextDescriptor &descriptor) noexcept;

} // namespace lacon
#endif
