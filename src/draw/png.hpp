// LVGL libpng adaptation; provenance and MIT notice: png.cpp.
#ifndef LACON_DRAW_PNG_HPP
#define LACON_DRAW_PNG_HPP

#include "draw_buffer.hpp"

namespace lacon {

// Synchronous full decode into an owned straight-alpha ARGB8888 (B,G,R,A) buffer.
// Caller owns the returned DrawBuffer and deletes it after all Image bindings and
// queued tasks have ended. No cache, retained file handle or retained input bytes.
// nullptr on invalid input, I/O/decode failure, unsupported size or allocation failure.
// With LACON_USE_PNG=0 both functions return nullptr without allocating.
// libpng performs its own temporary allocations during these explicit load calls.

DrawBuffer *load_png(const char *path) noexcept;
DrawBuffer *decode_png(const void *data, size_t size) noexcept;

} // namespace lacon
#endif
