#include "sdl_app.hpp"
#include "core/object.hpp"
#include "display/display.hpp"
#include "drivers/sdl_window.hpp"
#include "drivers/sdl_pointer_input.hpp"
#include "drivers/sdl_event_loop.hpp"

#include <SDL.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace examples {

bool parse_sdl_options(int argc, char **argv, SdlOptions &options) noexcept {
    if (argc == 2) {
        options = { argv[1], 0 };
        return true;
    }

    if (argc == 4 && std::strcmp(argv[2], "--frames") == 0) {
        char      *end = nullptr;
        const long count = std::strtol(argv[3], &end, 10);

        if (end != argv[3] && !*end && count >= 0 && count <= 1000000) {
            options = { argv[1], unsigned(count) };
            return true;
        }
    }

    std::fprintf(stderr, "Usage: %s FONT.ttf [--frames 0..1000000]\n", argv[0]);
    return false;
}

int run_sdl(lacon::Object &root, const char *title, uint32_t width, uint32_t height, unsigned frame_limit) noexcept {
    using namespace lacon;

    DrawBuffer buffer;

    if (!buffer.allocate(width, height, ColorFormat::XRGB8888)) {
        std::fprintf(stderr, "Cannot allocate the example display buffer\n");
        return 1;
    }

    SdlWindow       window(title, width, height);
    Display         display(root, buffer, window);
    SdlPointerInput input(display);
    SdlEventLoop    events(window, &input);

    if (!window.valid() || !display.valid() || !input.valid() || !events.valid()) {
        std::fprintf(stderr, "Cannot initialize SDL example: %s\n", SDL_GetError());
        return 1;
    }

    unsigned frames = 0;

    while (events.poll()) {
        if (!display.refresh() || !window.present()) {
            std::fprintf(stderr, "Cannot refresh SDL example: %s\n", SDL_GetError());
            return 1;
        }
        if (frame_limit && ++frames >= frame_limit)
            break;
        SDL_Delay(16);
    }
    return 0;
}

} // namespace examples
