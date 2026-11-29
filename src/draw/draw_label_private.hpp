// Internal text iteration; LVGL provenance and MIT notice: draw_label.cpp.
#ifndef LACON_DRAW_LABEL_PRIVATE_HPP
#define LACON_DRAW_LABEL_PRIVATE_HPP

#include "draw.hpp"
#include "core/text_private.hpp"

namespace lacon {

struct TextLine {
    std::size_t length = 0; // Includes newline or skipped wrap spaces.
    int32_t     width = 0;
};

bool text_line(const TextDescriptor &descriptor, const char *text, int32_t width, TextLine &line) noexcept;
bool text_descriptor_valid(const TextDescriptor &descriptor) noexcept;

} // namespace lacon
#endif
