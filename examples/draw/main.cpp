#include "draw/draw.hpp"

#include <cstdio>

int main() {
    using namespace lacon;

    // RGB888 with explicit padding; the layer uses absolute coordinates.
    uint8_t    memory[6 * 28] = {};
    DrawBuffer buffer;

    if (!buffer.attach(memory, sizeof(memory), 8, 6, ColorFormat::RGB888, 28))
        return 1;

    Layer          layer(buffer, { 10, 20 });
    FillDescriptor background { Color::hex(0x0000ff), 255 };
    FillDescriptor overlay { Color::hex(0xff0000), 128 };
    LineDescriptor horizontal {
        {10,  20},
        { 18, 20},
        Color::hex(0xffffff),
        1,
        255
    };
    LineDescriptor vertical {
        {16,  21},
        { 16, 26},
        Color::hex(0x00ff00),
        2,
        255
    };

    if (!layer.valid() || !layer.fill(layer.bounds(), background) ||
        !layer.set_clip({ 12, 21, 15, 24 }) || !layer.fill(layer.bounds(), overlay))
        return 1;

    overlay.color = Color::hex(0x00ff00); // Already submitted task keeps its red copy.
    if (!layer.set_clip(layer.bounds()) || !layer.line(horizontal) || !layer.line(vertical) ||
        buffer.pixel(2, 1)[0] != 0 || !render_software(layer) || layer.has_tasks())
        return 1;

    const uint8_t *mixed = buffer.pixel(2, 1);

    if (mixed[0] != 126 || mixed[1] != 0 || mixed[2] != 127 ||
        buffer.pixel(0, 0)[0] != 255 || buffer.pixel(7, 0)[2] != 255 ||
        buffer.pixel(0, 1)[0] != 255 || buffer.pixel(0, 1)[2] != 0 ||
        buffer.pixel(5, 1)[1] != 255 || buffer.pixel(6, 5)[1] != 255 ||
        buffer.pixel(7, 5)[1] != 0 || memory[24] != 0 || memory[27] != 0)
        return 1;

    // The greater line endpoint is excluded; unchanged outside the clip.
    horizontal = {
        {14,  25},
        { 10, 25},
        Color::hex(0xffffff),
        1,
        255
    };
    if (!layer.line(horizontal) || !render_software(layer) ||
        buffer.pixel(3, 5)[2] != 255 || buffer.pixel(4, 5)[2] != 0)
        return 1;

    if (!layer.fill(layer.bounds(), background))
        return 1;
    layer.discard();
    if (layer.has_tasks() || buffer.pixel(0, 0)[2] != 255 ||
        layer.line({
            { 10, 20 },
            { 14, 24 },
            {},
            -1,
            255
    }) ||
        !layer.set_clip({ 100, 100, 101, 101 }) ||
        !layer.fill(layer.bounds(), background) || layer.has_tasks())
        return 1;

    // Straight-alpha destination: two half-opacity layers, LVGL integer rounding.
    DrawBuffer alpha;

    if (!alpha.allocate(2, 1, ColorFormat::ARGB8888))
        return 1;
    alpha.clear();

    Layer alpha_layer(alpha);

    if (!alpha_layer.fill(alpha_layer.bounds(), { Color::hex(0xff0000), 128 }) ||
        !alpha_layer.fill({ 0, 0, 0, 0 }, { Color::hex(0x0000ff), 128 }) ||
        !alpha_layer.fill({ 1, 0, 1, 0 }, { Color::hex(0x00ff00), 253 }) ||
        !render_software(alpha_layer))
        return 1;

    const uint8_t *result = alpha.pixel(0, 0);

    if (result[0] != 170 || result[1] != 0 || result[2] != 85 || result[3] != 192 ||
        alpha.pixel(1, 0)[1] != 255 || alpha.pixel(1, 0)[3] != 255)
        return 1;

    // XRGB partial opacity preserves X; opacity <=2 is skipped, >=253 covers.
    uint8_t    xrgb_memory[4] = { 255, 0, 0, 42 };
    DrawBuffer xrgb;

    if (!xrgb.attach(xrgb_memory, sizeof(xrgb_memory), 1, 1, ColorFormat::XRGB8888))
        return 1;

    Layer xrgb_layer(xrgb);

    if (!xrgb_layer.fill(xrgb_layer.bounds(), { Color::hex(0xff0000), 2 }) || xrgb_layer.has_tasks() ||
        !xrgb_layer.fill(xrgb_layer.bounds(), { Color::hex(0xff0000), 128 }) ||
        !render_software(xrgb_layer) || xrgb_memory[0] != 126 || xrgb_memory[2] != 127 || xrgb_memory[3] != 42)
        return 1;

    std::printf("RGB mix: R=%u B=%u; ARGB mix: A=%u R=%u B=%u\n", unsigned(mixed[2]), unsigned(mixed[0]), unsigned(result[3]), unsigned(result[2]), unsigned(result[0]));
    std::puts("draw example: OK");
    return 0;
}
