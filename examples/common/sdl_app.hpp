#ifndef LACON_EXAMPLES_SDL_APP_HPP
#define LACON_EXAMPLES_SDL_APP_HPP

#include <stdint.h>

namespace lacon {

class Object;
class Group;
class Display;
class SdlWindow;
}

namespace examples {

// Register focusable controls in tree order and add visible FocusKey styles.

bool setup_keyboard(lacon::Group &group, lacon::Object &root) noexcept;

struct SdlOptions {
    const char *font_path = nullptr;
    unsigned    frame_limit = 0; // Zero: until close/Escape.
};

// FONT.ttf [--frames 0..1000000]. With font_required=false: [--frames N].
// Prints usage on invalid arguments.

bool parse_sdl_options(int argc, char **argv, SdlOptions &options, bool font_required = true) noexcept;

// Borrows the ready scene. Owns only example output/input resources on the stack.
// Optional update runs before refresh with SDL milliseconds; false reports failure.
// Context is borrowed for the duration of run_sdl; callback must not delete root.
// Returns 0 on close/frame limit, 1 on initialization/update/refresh/present failure.

int run_sdl(lacon::Object &root, const char *title, uint32_t width, uint32_t height, unsigned frame_limit = 0, bool (*update)(void *, uint32_t) = nullptr, void *context = nullptr) noexcept;

// Same input/event loop with a caller-owned Display/window (e.g. partial mode).
int run_sdl(lacon::Object &root, lacon::Display &display, lacon::SdlWindow &window, unsigned frame_limit = 0, bool (*update)(void *, uint32_t) = nullptr, void *context = nullptr) noexcept;

} // namespace examples
#endif
