// Internal LVGL UTF-8 helpers; provenance and MIT notice: text.cpp.

#ifndef LACON_CORE_TEXT_PRIVATE_HPP
#define LACON_CORE_TEXT_PRIVATE_HPP

#include <cstddef>
#include <stdint.h>

namespace lacon {

// Permissive renderer iteration: advances at least one byte on malformed input.

uint32_t text_next(const char *text, std::size_t &offset) noexcept;

// Strict Unicode scalar decoding for editing/input; false on malformed UTF-8 or end.

bool text_next_valid(const char *text, std::size_t &offset, uint32_t &value) noexcept;

// NUL-terminated UTF-8, returns byte length; zero on invalid scalar.

unsigned text_encode(uint32_t value, char output[5]) noexcept;

} // namespace lacon

#endif
