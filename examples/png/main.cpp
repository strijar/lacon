#include "draw/png.hpp"
#include "widgets/image.hpp"
#include "display/display.hpp"

#include <cstdio>
#include <new>

// Original 2x1 PNG: opaque red, half-transparent blue. No bundled external assets.
static const uint8_t sample[] = {
    0x89,
    0x50,
    0x4e,
    0x47,
    0x0d,
    0x0a,
    0x1a,
    0x0a,
    0x00,
    0x00,
    0x00,
    0x0d,
    0x49,
    0x48,
    0x44,
    0x52,
    0x00,
    0x00,
    0x00,
    0x02,
    0x00,
    0x00,
    0x00,
    0x01,
    0x08,
    0x06,
    0x00,
    0x00,
    0x00,
    0xf4,
    0x22,
    0x7f,
    0x8a,
    0x00,
    0x00,
    0x00,
    0x0e,
    0x49,
    0x44,
    0x41,
    0x54,
    0x78,
    0x9c,
    0x63,
    0xf8,
    0xcf,
    0xc0,
    0x00,
    0x42,
    0x0d,
    0x00,
    0x0f,
    0x7a,
    0x03,
    0x7e,
    0x77,
    0xe9,
    0x7f,
    0x97,
    0x00,
    0x00,
    0x00,
    0x00,
    0x49,
    0x45,
    0x4e,
    0x44,
    0xae,
    0x42,
    0x60,
    0x82
};

class Output : public lacon::DisplayOutput {
  public:
    bool flush(const lacon::Area &, const lacon::DrawBuffer &, lacon::Point) noexcept override {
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

static bool show(const lacon::DrawBuffer &source, const char *output_path) {
    using namespace lacon;

    DrawBuffer target;
    Output     output;
    Object     root;

    if (!target.allocate(source.width(), source.height(), ColorFormat::XRGB8888) ||
        !root.set_size(int32_t(source.width()), int32_t(source.height())))
        return false;

    auto *image = new (std::nothrow) Image(&root);

    if (!image || !image->set_size(root.width(), root.height()) || !image->set_source(&source))
        return false;

    Display display(root, target, output);

    return display.valid() && display.refresh() && (!output_path || save_ppm(output_path, target));
} // Tree and tasks are destroyed before the caller frees the PNG buffer.

int main(int argc, char **argv) {
    using namespace lacon;

    if (argc > 3) {
        std::fprintf(stderr, "Usage: %s [input.png [output.ppm]]\n", argv[0]);
        return 1;
    }

    DrawBuffer *source = decode_png(sample, sizeof(sample));

    if (!source)
        return 1;

    const bool pixels_ok = source->width() == 2 && source->height() == 1 &&
                           source->format() == ColorFormat::ARGB8888 && source->pixel(0, 0)[2] == 255 &&
                           source->pixel(0, 0)[3] == 255 && source->pixel(1, 0)[0] == 255 && source->pixel(1, 0)[3] == 128;
    const bool shown = pixels_ok && show(*source, nullptr);

    delete source;
    if (!shown)
        return 1;

    // Truncation after IHDR exercises cleanup after a successful begin-read.
    DrawBuffer *invalid = decode_png(sample, 48);
    const bool  rejected = invalid == nullptr;

    delete invalid;
    if (!rejected)
        return 1;

    if (argc >= 2) {
        source = load_png(argv[1]);
        if (!source) {
            std::fprintf(stderr, "Cannot decode PNG: %s\n", argv[1]);
            return 1;
        }

        const bool ok = show(*source, argc == 3 ? argv[2] : nullptr);

        std::printf("PNG: %u x %u\n", source->width(), source->height());
        delete source;
        if (!ok)
            return 1;
    }

    std::puts("png example: OK");
    return 0;
}
