#include "draw/draw.hpp"
#include "sdl_app.hpp"
#include "core/object.hpp"
#include "display/display.hpp"
#include "drivers/sdl_window.hpp"
#include "drivers/sdl_pointer_input.hpp"
#include "drivers/sdl_keyboard_input.hpp"
#include "drivers/sdl_event_loop.hpp"

#include <SDL.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace examples {

bool setup_keyboard(lacon::Group &group, lacon::Object &root) noexcept {
    using namespace lacon;

    if (root.focusable()) {
        if (!group.add(root) ||
            !root.set_local_style(StyleProperty::BgColor, Color::hex(0x785a20), { Part::Main, State::FocusKey }) ||
            !root.set_local_style(StyleProperty::BgColor, Color::hex(0xffd86b), { Part::Knob, State::FocusKey }))
            return false;
    }
    for (Object *child = root.first_child(); child; child = child->next_sibling()) {
        if (!setup_keyboard(group, *child))
            return false;
    }
    return true;
}

bool parse_sdl_options(int argc, char **argv, SdlOptions &options, bool font_required) noexcept {
    const int first_option = font_required ? 2 : 1;

    if (argc == first_option) {
        options = { font_required ? argv[1] : nullptr, 0 };
        return true;
    }

    if (argc == first_option + 2 && std::strcmp(argv[first_option], "--frames") == 0) {
        char      *end = nullptr;
        const long count = std::strtol(argv[first_option + 1], &end, 10);

        if (end != argv[first_option + 1] && !*end && count >= 0 && count <= 1000000) {
            options = { font_required ? argv[1] : nullptr, unsigned(count) };
            return true;
        }
    }

    std::fprintf(stderr, "Usage: %s %s[--frames 0..1000000]\n", argv[0], font_required ? "FONT.ttf " : "");
    return false;
}

int run_sdl(lacon::Object &root, const char *title, uint32_t width, uint32_t height, unsigned frame_limit, bool (*update)(void *, uint32_t), void *context) noexcept {
    using namespace lacon;

    DrawBuffer buffer;

    if (!buffer.allocate(width, height, render_target_format())) {
        std::fprintf(stderr, "Cannot allocate the example display buffer\n");
        return 1;
    }

    SdlWindow window(title, width, height);
    Display   display(root, buffer, window);

    return run_sdl(root, display, window, frame_limit, update, context);
}

int run_sdl(lacon::Object &root, lacon::Display &display, lacon::SdlWindow &window, unsigned frame_limit, bool (*update)(void *, uint32_t), void *context) noexcept {
    using namespace lacon;

    Group group;

    if (!setup_keyboard(group, root))
        return 1;
    SdlPointerInput  input(display);
    SdlKeyboardInput keyboard(group);
    SdlEventLoop     events(window, &input, &keyboard);
    group.focus_next();
    std::puts("Tab / Shift+Tab: focus; Enter: activate; arrows: value; Escape: cancel; Ctrl+Q: quit");

    if (!window.valid() || !display.valid() || !input.valid() || !events.valid()) {
        std::fprintf(stderr, "Cannot initialize SDL example: %s\n", SDL_GetError());
        return 1;
    }

    unsigned frames = 0;

    while (events.poll()) {
        if (update && !update(context, SDL_GetTicks())) {
            std::fprintf(stderr, "Cannot update example scene\n");
            return 1;
        }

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
