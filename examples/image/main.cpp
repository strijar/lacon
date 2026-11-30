#include "widgets/image.hpp"
#include "display/display.hpp"

#include <cstdio>
#include <new>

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

// Small checks of the public draw API: all supported format pairs, row padding,
// clipped source offsets, straight alpha, and rejection of aliased storage.
static bool check_formats() {
    using namespace lacon;

    const ColorFormat formats[] = { ColorFormat::RGB888, ColorFormat::XRGB8888, ColorFormat::ARGB8888 };

    for (ColorFormat src_format : formats) {
        for (ColorFormat dst_format : formats) {
            DrawBuffer source, target, alias;

            if (!source.allocate(4, 3, src_format, 24) || !target.allocate(3, 2, dst_format, 20))
                return false;
            source.clear();
            target.clear();

            uint8_t *pixel = source.pixel(2, 1);

            pixel[2] = 200;
            if (src_format == ColorFormat::ARGB8888)
                pixel[3] = 128;

            Layer           layer(target, { 10, 20 });
            ImageDescriptor descriptor { &source, 128 };

            if (!layer.set_clip({ 11, 20, 11, 20 }) || !layer.image({ 9, 19 }, descriptor) || !render_software(layer))
                return false;

            const uint8_t  alpha = src_format == ColorFormat::ARGB8888 ? 64 : 128;
            const uint8_t *result = target.pixel(1, 0);
            const uint8_t  red = dst_format == ColorFormat::ARGB8888 ? 200 : uint8_t((200u * alpha) >> 8);

            if (result[2] != red || (dst_format == ColorFormat::ARGB8888 && result[3] != alpha) || target.pixel(0, 0)[2] != 0 || target.pixel(1, 1)[2] != 0)
                return false;

            if (!alias.attach(target.data(), target.capacity(), 3, 2, dst_format, 20))
                return false;
            descriptor.source = &alias;
            if (layer.image({ 10, 20 }, descriptor) || layer.has_tasks())
                return false;
        }
    }
    return true;
}

int main(int argc, char **argv) {
    using namespace lacon;

    if (argc > 2) {
        std::fprintf(stderr, "Usage: %s [output.ppm]\n", argv[0]);
        return 1;
    }
    if (!check_formats())
        return 1;

    // The shared source outlives all Image objects. Native-size pixels, padded rows.
    DrawBuffer source, target;
    Output     output;
    Object     root;

    if (!source.allocate(96, 64, ColorFormat::ARGB8888, 400) ||
        !target.allocate(240, 100, ColorFormat::XRGB8888) || !root.set_size(240, 100) ||
        !root.set_local_style(StyleProperty::BgColor, Color::hex(0x304050)) ||
        !root.set_local_style(StyleProperty::BgOpacity, 255))
        return 1;

    source.clear();

    for (uint32_t y = 0; y < source.height(); ++y) {
        for (uint32_t x = 0; x < source.width(); ++x) {
            uint8_t *pixel = source.pixel(x, y);

            pixel[0] = 40;
            pixel[1] = uint8_t(y * 4);
            pixel[2] = 240;
            pixel[3] = uint8_t(x * 255 / 95);
        }
    }

    auto *full = new (std::nothrow) Image(&root);
    auto *cropped = new (std::nothrow) Image(&root);

    if (!full || !cropped || !full->set_position(8, 8) || !full->set_size(112, 84) ||
        !cropped->set_position(152, 24) || !cropped->set_size(64, 48) ||
        !full->set_source(&source) || !cropped->set_source(&source) ||
        !cropped->set_local_style(StyleProperty::ImageOpacity, 160))
        return 1;

    Display display(root, target, output);

    if (!display.valid() || !display.refresh() || (argc == 2 && !save_ppm(argv[1], target)))
        return 1;

    // External pixel edits require explicit invalidation of every borrower.
    source.clear();
    full->invalidate();
    cropped->invalidate();
    if (!display.pending() || !display.refresh() || target.pixel(64, 50)[2] != 0x30)
        return 1;

    if (!full->set_source(nullptr) || !display.refresh())
        return 1;

    std::puts("image example: OK");
    return 0;
}
