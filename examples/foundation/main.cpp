#include "core/object.hpp"
#include "core/color.hpp"
#include "core/math.hpp"

#include <cstdio>
#include <new>

static void print_area(const char *name, lacon::Area area) {
    std::printf("%s: (%ld,%ld)..(%ld,%ld), %ld x %ld\n", name, long(area.x1), long(area.y1), long(area.x2), long(area.y2), long(area.width()), long(area.height()));
}

int main() {
    using namespace lacon;

    Object root;

    if (!root.set_position(100, 50) || !root.set_size(320, 240)) {
        return 1;
    }

    Object *panel = new (std::nothrow) Object(&root);

    if (!panel || !panel->area().empty() || panel->position().x != 0 ||
        !panel->set_position(-10, 20) || !panel->set_size(80, 40)) {
        return 1; // root owns every successfully created descendant.
    }

    Object *child = new (std::nothrow) Object(panel);

    if (!child || !child->set_position(5, 3) || !child->set_size(10, 5)) {
        return 1;
    }

    print_area("child before root move", child->area());
    if (!root.set_position(120, 60) || child->position().x != 5 || child->position().y != 3 ||
        child->absolute_position().x != 115 || child->absolute_position().y != 83) {
        return 1;
    }
    print_area("child after root move", child->area());

    const Point absolute = child->local_to_absolute({ 2, 1 });
    const Point local = child->absolute_to_local(absolute);

    if (absolute.x != 117 || absolute.y != 84 || local.x != 2 || local.y != 1 ||
        !child->set_absolute_position(115, 83) || child->set_size(-1, 5) ||
        !root.set_size(0, 0)) {
        return 1;
    }

    // The empty root fits, but its descendants would not. Nothing may move.
    if (root.set_absolute_position(coord_max, 0) || root.position().x != 120 ||
        child->absolute_position().x != 115 || child->absolute_position().y != 83) {
        return 1;
    }

    const Area clip { 118, 82, 122, 85 };
    Area       intersection;
    const Area joined = child->area().joined(clip);

    if (!child->area().intersect(clip, intersection) || intersection.pixel_count() != 15 ||
        joined.width() != 10 || joined.height() != 6) {
        return 1;
    }
    print_area("intersection", intersection);
    print_area("bounding union", joined);

    const Area   outer { 0, 0, 9, 9 };
    Area         strips[4];
    const int8_t count = outer.difference({ 2, 2, 7, 7 }, strips);
    uint64_t     remaining = 0;

    for (int8_t i = 0; i < count; ++i) {
        remaining += strips[i].pixel_count();
    }

    if (count != 4 || remaining != 64 || !outer.intersect({ 9, 9, 20, 20 }, intersection) ||
        intersection.pixel_count() != 1 || outer.intersect({ 10, 0, 20, 9 }, intersection) ||
        !intersection.empty() || Area {}.pixel_count() != 0) {
        return 1;
    }

    Area  rotated = Area::from_position_size({ 0, 0 }, { 10, 5 });
    Point point { 10, 0 };

    if (!transform_area(rotated, 900, scale_one, scale_one, { 0, 0 }) ||
        rotated.x1 != -5 || rotated.y1 != 0 || rotated.width() != 5 || rotated.height() != 10 ||
        !transform_point(point, 900, scale_one, scale_one, { 0, 0 }) || point.x != 0 || point.y != 10) {
        return 1;
    }
    print_area("90 degree rotation", rotated);

    const Color      red = Color::hex(0xff0000);
    const Color      blended = mix(red, Color::rgb(0, 0, 255), 128);
    Color32          alpha = Color32::from_color(red, 128);
    const SqrtResult root_two = lacon::sqrt(2);
    const SqrtResult root_max = lacon::sqrt(UINT32_MAX);

    alpha.premultiply();
    if (red.to_rgb565() != 0xf800 || Color::from_rgb565(0xf800).red != 248 ||
        blended.to_rgb888() != 0x80007f || alpha.to_argb8888() != 0x807f0000 ||
        Color32::from_argb8888(0x80402010).to_argb8888() != 0x80402010 ||
        bytes_per_pixel(ColorFormat::RGB888) != 3 || !has_alpha(ColorFormat::ARGB8888) ||
        has_alpha(ColorFormat::XRGB8888) || Color::hex(0xffffff).luminance() != 255 ||
        root_two.integer != 1 || root_two.fraction != 96 || root_max.integer != 65535 ||
        sin_degrees(-90) != -trigo_one || cos_degrees(360) != trigo_one ||
        map(25, 100, 0, 0, 200) != 150 || map(5, 5, 5, 7, 9) != 7 ||
        map(0, INT32_MIN, INT32_MAX, INT32_MIN, INT32_MAX) != 0 ||
        map(INT32_MAX, INT32_MIN, INT32_MAX, INT32_MIN, INT32_MAX) != INT32_MAX) {
        return 1;
    }

    std::printf("RGB mix: %06lx, premultiplied ARGB: %08lx\n", static_cast<unsigned long>(blended.to_rgb888()), static_cast<unsigned long>(alpha.to_argb8888()));
    std::puts("foundation example: OK");
    return 0;
}
