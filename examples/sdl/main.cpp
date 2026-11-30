#include "draw/draw.hpp"
#include "drivers/sdl_window.hpp"
#include "drivers/sdl_event_loop.hpp"
#include "display/display.hpp"
#include "core/object.hpp"
#include "widgets/label.hpp"

#include <SDL.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

class Grid : public lacon::Object {
  public:
    explicit Grid(Object *parent) noexcept
        : Object(parent) {
    }

  protected:
    bool on_draw(lacon::Layer &layer) const noexcept override {
        const lacon::Area  a = area();
        const lacon::Color color = lacon::Color::hex(0x2d4057);

        if (!Object::on_draw(layer))
            return false;

        for (int32_t x = a.x1; x <= a.x2; x += 32) {
            if (!layer.line({
                    {x,  a.y1    },
                    { x, a.y2 + 1},
                    color,
                    1,
                    draw_opacity()
            }))
                return false;
        }

        for (int32_t y = a.y1; y <= a.y2; y += 32) {
            if (!layer.line({
                    {a.x1,      y},
                    { a.x2 + 1, y},
                    color,
                    1,
                    draw_opacity()
            }))
                return false;
        }

        return true;
    }
};

static bool background(lacon::Object &object, uint32_t color, int32_t opacity = 255) {
    return object.set_local_style(lacon::StyleProperty::BgColor, lacon::Color::hex(color)) &&
           object.set_local_style(lacon::StyleProperty::BgOpacity, opacity);
}

int main(int argc, char **argv) {
    using namespace lacon;

    unsigned frame_limit = 0; // Interactive by default; finite mode for headless runs.

    const char *font_path = nullptr;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--font") == 0 && i + 1 < argc) {
            font_path = argv[++i];
        } else if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            char      *end = nullptr;
            const long count = std::strtol(argv[++i], &end, 10);

            if (!end || *end || count < 1 || count > 1000000)
                return 1;
            frame_limit = unsigned(count);
        } else {
            std::fprintf(stderr, "Usage: %s [--frames 1..1000000] [--font FONT.ttf]\n", argv[0]);
            return 1;
        }
    }
    Font font(font_path, 24); // Borrowed by Label; outlives the tree. Optional in this example.
    if (font_path && !font.valid()) {
        std::fprintf(stderr, "Cannot load font: %s\n", font_path);
        return 1;
    }

    DrawBuffer buffer;
    Object     root;

    if (!buffer.allocate(640, 360, render_target_format(), 640 * bytes_per_pixel(render_target_format()) + 16) ||
        !root.set_size(640, 360) || !background(root, 0x101923))
        return 1;

    Grid   *grid = new (std::nothrow) Grid(&root);
    Object *moving = new (std::nothrow) Object(&root);
    Object *overlay = new (std::nothrow) Object(&root);

    if (!grid || !moving || !overlay ||
        !grid->set_position(32, 32) || !grid->set_size(576, 296) ||
        !moving->set_position(48, 132) || !moving->set_size(112, 96) || !background(*moving, 0x14b8a6) ||
        !overlay->set_position(296, 88) || !overlay->set_size(160, 184) || !background(*overlay, 0xf59e0b, 160))
        return 1;

    if (font.valid()) {
        auto *title = new (std::nothrow) Label(&root);

        if (!title || !title->set_position(40, 40) || !title->set_size(560, 72) ||
            !title->set_font(font) ||
            !title->set_local_style(StyleProperty::TextColor, Color::hex(0xffffff)) ||
            !title->set_text(u8"Lacon — FreeType\nТекст поверх software renderer"))
            return 1;
    }

    SdlWindow window("Lacon — software draw / SDL2 — Esc to close", 640, 360);

    if (!window.valid()) {
        std::fprintf(stderr, "SDL initialization: %s\n", SDL_GetError());
        return 1;
    }

    Display  display(root, buffer, window);
    unsigned frames = 0;
    int32_t  x = 48;
    int32_t  direction = 4;

    SdlEventLoop sdl_events(window); // Window lifecycle only; no mouse driver needed.

    if (!display.valid() || !sdl_events.valid())
        return 1;

    EventLoop &events = sdl_events;

    while (events.poll()) {
        if (!display.refresh() || !window.present()) {
            std::fprintf(stderr, "Display/SDL output failed: %s\n", SDL_GetError());
            return 1;
        }
        ++frames;

        if (frame_limit && frames >= frame_limit)
            break;

        if (x >= 480 || x <= 48)
            direction = x <= 48 ? 4 : -4;
        x += direction;

        if (!moving->set_position(x, 132))
            return 1;
        SDL_Delay(16); // Demo pacing, not a library timer/animation subsystem.
    }

    std::printf("sdl example: OK (%u frames)\n", frames);
    return 0;
}
