#include "widgets/label.hpp"
#include "display/display.hpp"

#include <cstdio>
#include <new>

class Output : public lacon::DisplayOutput {
  public:
    unsigned flushes = 0;

    bool flush(const lacon::Area &, const lacon::DrawBuffer &, lacon::Point) noexcept override {
        ++flushes;
        return true;
    }
};

// Optional PPM output keeps this example usable without a window system.
static bool save_ppm(const char *path, const lacon::DrawBuffer &buffer) {
    FILE *file = std::fopen(path, "wb");

    if (!file)
        return false;

    bool ok = std::fprintf(file, "P6\n%u %u\n255\n", buffer.width(), buffer.height()) > 0;

    for (uint32_t y = 0; y < buffer.height() && ok; ++y) {
        for (uint32_t x = 0; x < buffer.width(); ++x) {
            const uint8_t *pixel = buffer.pixel(x, y);
            const uint8_t  rgb[] = { pixel[2], pixel[1], pixel[0] };

            if (std::fwrite(rgb, 1, 3, file) != 3) {
                ok = false;
                break;
            }
        }
    }
    return std::fclose(file) == 0 && ok;
}

int main(int argc, char **argv) {
    using namespace lacon;
    if (argc < 2 || argc > 3) {
        std::fprintf(stderr, "Usage: %s FONT.ttf [output.ppm]\n", argv[0]);
        return 1;
    }
    // Resources precede their borrowers: font and style outlive the entire tree.
    Font       font(argv[1], 24);
    Style      text_style;
    DrawBuffer buffer;
    Output     output;
    Object     root;

    if (!font.valid()) {
        std::fprintf(stderr, "Cannot load scalable Unicode font: %s\n", argv[1]);
        return 1;
    }
    if (!buffer.allocate(480, 200, ColorFormat::XRGB8888, 480 * 4 + 16) ||
        !root.set_size(480, 200) ||
        !text_style.set(StyleProperty::TextFont, &font) ||
        !text_style.set(StyleProperty::TextColor, Color::hex(0xf0e8d8)) ||
        !root.add_style(text_style))
        return 1;

    auto *label = new (std::nothrow) Label(&root);
    if (!label || !label->set_position(16, 12) || !label->set_size(260, 176) ||
        !label->set_local_style(StyleProperty::TextLineSpace, 4) ||
        !label->set_local_style(StyleProperty::TextAlign, int32_t(TextAlign::Center)) ||
        !label->set_text(u8"Lacon / FreeType\nПривет, мир! UTF-8\nText wraps at the label boundary."))
        return 1;

    Size wrapped, clipped;

    if (!label->text_size(wrapped) || !label->set_long_mode(LabelLongMode::Clip) ||
        !label->text_size(clipped) || wrapped.height <= clipped.height ||
        !label->set_long_mode(LabelLongMode::Wrap))
        return 1;
    std::printf("Wrap: %ld x %ld; Clip: %ld x %ld\n", long(wrapped.width), long(wrapped.height), long(clipped.width), long(clipped.height));

    Display display(root, buffer, output);
    if (!display.valid() || !display.refresh() || output.flushes != 1)
        return 1;
    // Verify visible glyphs and the content clip, not a platform-specific font image.
    bool ink = false;

    for (uint32_t y = 0; y < buffer.height(); ++y) {
        for (uint32_t x = 0; x < buffer.width(); ++x) {
            const uint8_t *pixel = buffer.pixel(x, y);

            if (pixel[0] || pixel[1] || pixel[2]) {
                if (!label->area().contains(Point { int32_t(x), int32_t(y) }))
                    return 1;
                ink = true;
            }
        }
    }
    if (!ink || (argc == 3 && !save_ppm(argv[2], buffer)))
        return 1;

    // set_text safely copies even from its own buffer; changes invalidate the label.
    if (!label->set_text(label->text() + 8) || !display.pending() || !display.refresh())
        return 1;
    if (!label->set_text(nullptr) || !display.refresh())
        return 1;
    if (!label->text_size(clipped) || clipped.width != 0 || clipped.height != font.line_height())
        return 1;
    std::puts("label example: OK");
    return 0;
}
