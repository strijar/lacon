#ifndef LACON_EXAMPLES_SDL_APP_HPP
#define LACON_EXAMPLES_SDL_APP_HPP

#include <stdint.h>

namespace lacon {

class Object;
class Group;
}

namespace examples {

// Register focusable controls in tree order and add visible FocusKey styles.

bool setup_keyboard(lacon::Group &group, lacon::Object &root) noexcept;

struct SdlOptions {
    const char *font_path = nullptr;
    unsigned    frame_limit = 0; // Zero: until close/Escape.
};

// FONT.ttf [--frames 0..1000000]. Prints usage on invalid arguments.

bool parse_sdl_options(int argc, char **argv, SdlOptions &options) noexcept;

// Borrows the ready scene. Owns only example output/input resources on the stack.
// Returns 0 on close/frame limit, 1 on initialization/refresh/present failure.

int run_sdl(lacon::Object &root, const char *title, uint32_t width, uint32_t height, unsigned frame_limit = 0) noexcept;

} // namespace examples
#endif
