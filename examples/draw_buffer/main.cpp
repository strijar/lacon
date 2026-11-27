#include "draw/draw_buffer.hpp"

#include <cstdio>
#include <cstring>

int main() {
    using namespace lacon;

    // Two RGB888 pixels per row, plus two padding bytes. External ownership.
    uint8_t    memory[16];
    DrawBuffer external;
    DrawBuffer owned;
    const Area full { 0, 0, 1, 1 };

    std::memset(memory, 0xaa, sizeof(memory));
    if (!external.attach(memory, sizeof(memory), 2, 2, ColorFormat::RGB888, 8) ||
        !owned.allocate(2, 2, ColorFormat::RGB888) || external.owns_data() ||
        !owned.owns_data() || owned.stride() != 6 || owned.capacity() != 12 ||
        reinterpret_cast<uintptr_t>(owned.data()) % 4 != 0)
        return 1;

    // Byte access works with arbitrary stride/alignment; RGB888 is B,G,R.
    uint8_t *red = external.pixel(1, 1);

    red[0] = 0;
    red[1] = 0;
    red[2] = 255;
    if (!owned.copy_from(external, full, full) || owned.pixel(1, 1)[2] != 255 ||
        owned.pixel(2, 0) != nullptr || external.pixel(1, 1) != memory + 11)
        return 1;

    // Inclusive clipping clears only the second column; padding remains intact.
    external.clear({ 1, -2, 8, 5 });
    if (memory[0] != 0xaa || memory[3] != 0 || memory[6] != 0xaa ||
        memory[11] != 0 || memory[14] != 0xaa)
        return 1;

    // Failed operations preserve the previous storage and dimensions.
    uint8_t *original = owned.data();

    if (owned.allocate(2, 2, ColorFormat::RGB888, 5) ||
        owned.allocate(1, 2, ColorFormat::A8, SIZE_MAX) ||
        owned.attach(original, owned.capacity(), 2, 2, ColorFormat::RGB888) ||
        owned.reshape(20, 20, ColorFormat::ARGB8888) ||
        owned.copy_from(owned, full, full) ||
        owned.copy_from(external, { 0, 0, 2, 1 }, full) ||
        owned.data() != original || owned.width() != 2 || owned.pixel(1, 1)[2] != 255)
        return 1;

    // Like lv_draw_buf_reshape: metadata only; bytes do not move.
    if (!owned.reshape(3, 1, ColorFormat::ARGB8888) || owned.data() != original)
        return 1;
    owned.clear();
    if (owned.pixel(2, 0)[3] != 0)
        return 1;

    external.clear(); // Full clear includes padding.
    if (memory[6] != 0 || memory[15] != 0)
        return 1;
    external.reset(); // Borrowed storage is never freed.
    memory[0] = 42;

    std::printf("owned: %u x %u, stride=%zu, capacity=%zu; external byte=%u\n", owned.width(), owned.height(), owned.stride(), owned.capacity(), unsigned(memory[0]));
    std::puts("draw_buffer example: OK");
    return 0;
}
