#include "core/object.hpp"

#include <cstdio>
#include <new>

static unsigned long color(const lacon::Object &object, lacon::StyleProperty property, lacon::Part part = lacon::Part::Main) {
    return object.style_value(property, part).color.to_rgb888();
}

int main() {
    using namespace lacon;
    using Prop = StyleProperty;

    // Shared styles are declared before objects and therefore outlive them.
    Style   base;
    Style   pressed;
    Style   checked_focused;
    Style   accent;
    Object  root;
    Object  peer;
    Object *child = new (std::nothrow) Object(&root);

    if (!child || !base.set(Prop::BgColor, Color::hex(0x203040)) ||
        !base.set(Prop::BgOpacity, 255) || !base.set(Prop::Radius, 6) ||
        !base.set(Prop::TextColor, Color::hex(0xeeeeee)) ||
        !pressed.set(Prop::BgColor, Color::hex(0x406080)) ||
        !pressed.set(Prop::TextColor, Color::hex(0xffff00)) ||
        !checked_focused.set(Prop::BgColor, Color::hex(0x102030)) ||
        !accent.set(Prop::BgColor, Color::hex(0x008080))) {
        return 1;
    }

    if (!root.add_style(base) || !peer.add_style(base) ||
        !root.add_style(pressed, { Part::Main, State::Pressed }) ||
        !root.add_style(checked_focused, { Part::Main, State::Checked | State::Focused }) ||
        !root.set_local_style(Prop::BgColor, Color::hex(0x123456))) {
        return 1;
    }
    std::printf("local background: %06lx; shared background: %06lx\n", color(root, Prop::BgColor), color(peer, Prop::BgColor));
    if (color(root, Prop::BgColor) != 0x123456 || color(peer, Prop::BgColor) != 0x203040)
        return 1;

    // Pressed's mask is larger than Checked | Focused; default local loses.
    if (!root.set_state(State::Checked) || color(root, Prop::BgColor) != 0x123456 ||
        !root.set_state(State::Pressed | State::Checked | State::Focused) ||
        color(root, Prop::BgColor) != 0x406080 ||
        !root.set_local_style(Prop::BgColor, Color::hex(0xff8000), { Part::Main, State::Pressed }) ||
        color(root, Prop::BgColor) != 0xff8000 ||
        !root.remove_local_style(Prop::BgColor, { Part::Main, State::Pressed }) ||
        color(root, Prop::BgColor) != 0x406080) {
        return 1;
    }

    // Child is Default, but inherits TextColor from its Pressed parent.
    // Non-inherited background uses defaults, even on a secondary part.
    if (color(*child, Prop::TextColor, Part::Indicator) != 0xffff00 ||
        color(*child, Prop::BgColor) != 0xffffff ||
        child->style_value(Prop::BgOpacity).number != 0 ||
        root.style_value(Prop::BgOpacity, Part::Indicator).number != 0 ||
        !child->set_local_style(Prop::TextColor, Color::hex(0x00ff00)) ||
        color(*child, Prop::TextColor, Part::Indicator) != 0x00ff00 ||
        !child->set_local_style(Prop::TextColor, Color::hex(0xff00ff), { Part::Indicator, State::Default }) ||
        color(*child, Prop::TextColor, Part::Indicator) != 0xff00ff) {
        return 1;
    }
    std::printf("parent pressed: %06lx; child main/indicator text: %06lx / %06lx\n", color(root, Prop::BgColor), color(*child, Prop::TextColor), color(*child, Prop::TextColor, Part::Indicator));

    // Newest shared style wins ties. Reattach promotes an existing attachment.
    if (!peer.add_style(accent) || color(peer, Prop::BgColor) != 0x008080 ||
        !peer.add_style(base) || color(peer, Prop::BgColor) != 0x203040 ||
        peer.remove_style(&base) != 1 || color(peer, Prop::BgColor) != 0x008080 ||
        !peer.add_style(base) || !base.set(Prop::Radius, 12) ||
        root.style_value(Prop::Radius).number != 12 || peer.style_value(Prop::Radius).number != 12 ||
        !base.remove(Prop::Radius) || root.style_value(Prop::Radius).number != 0 ||
        color(peer, Prop::BgColor) != 0x203040) {
        return 1;
    }

    StyleValue value(int32_t(99));

    if (root.find_style_value(Prop::Radius, value) || value.number != 99 ||
        !root.get_local_style(Prop::BgColor, value) || value.color.to_rgb888() != 0x123456 ||
        base.set(Prop::BgColor, 42) || root.set_state(State::Any) ||
        child->remove_style(nullptr, { Part::Indicator, State::Any }) != 1 ||
        color(*child, Prop::TextColor, Part::Indicator) != 0x00ff00 ||
        !child->remove_local_style(Prop::TextColor) ||
        color(*child, Prop::TextColor, Part::Indicator) != 0xffff00) {
        return 1;
    }

    base.reset(); // Still attached, now empty; defaults are queried dynamically.
    if (peer.style_value(Prop::BgOpacity).number != 0 ||
        root.style_value(Prop::TransformScaleX).number != 256 ||
        root.style_value(Prop::TextFont).pointer != nullptr) {
        return 1;
    }

    std::puts("styles example: OK");
    return 0; // root destroys child and its local styles; shared styles remain external.
}
