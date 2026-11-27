#include "display/display.hpp"
#include "core/object.hpp"

#include <cstdio>
#include <new>

struct Output {
    unsigned    calls = 0;
    lacon::Area last;
    bool        fail = false;
};

static bool flush(const lacon::Area &area, const lacon::DrawBuffer &buffer, void *context) {
    auto &output = *static_cast<Output *>(context);

    ++output.calls;
    output.last = area;
    std::printf("flush (%ld,%ld)..(%ld,%ld), stride=%zu\n", long(area.x1), long(area.y1), long(area.x2), long(area.y2), buffer.stride());
    return !output.fail;
}

static uint32_t rgb(const lacon::DrawBuffer &buffer, unsigned x, unsigned y) {
    const uint8_t *p = buffer.pixel(x, y);

    return (uint32_t(p[2]) << 16) | (uint32_t(p[1]) << 8) | p[0];
}

static bool background(lacon::Object &object, uint32_t color) {
    return object.set_local_style(lacon::StyleProperty::BgColor, lacon::Color::hex(color)) &&
           object.set_local_style(lacon::StyleProperty::BgOpacity, 255);
}

class Marker : public lacon::Object {
  public:
    explicit Marker(Object *parent) noexcept
        : Object(parent) {
    }

  protected:
    bool on_draw(lacon::Layer &layer) const noexcept override {
        const lacon::Area a = area();

        return Object::on_draw(layer) && layer.line({
                                             {a.x1,      a.y1},
                                             { a.x2 + 1, a.y1},
                                             lacon::Color::hex(0xffff00),
                                             1,
                                             draw_opacity()
        });
    }
};

int main() {
    using namespace lacon;

    Output     output;
    DrawBuffer buffer;
    Object    *root = new (std::nothrow) Object;

    if (!root)
        return 1;
    if (!buffer.allocate(16, 8, ColorFormat::RGB888) || !root->set_size(16, 8) || !background(*root, 0xffffff)) {
        delete root;
        return 1;
    }

    // Caller owns root; it owns all children. Display only borrows the tree.
    Display display(*root, buffer, flush, &output);
    Object *panel = new (std::nothrow) Object(root);
    Object *overlay = new (std::nothrow) Object(root);
    Marker *marker = new (std::nothrow) Marker(root);

    if (!panel || !overlay || !marker) {
        delete root;
        return 1;
    }

    Object *child = new (std::nothrow) Object(panel);

    // The lambda keeps early-exit cleanup readable; no allocation or type erasure.
    const bool passed = [&]() {
        if (!child || !display.valid() || !panel->set_position(2, 1) || !panel->set_size(5, 4) || !background(*panel, 0xff0000) ||
            !child->set_position(4, 1) || !child->set_size(4, 3) || !background(*child, 0x0000ff) ||
            !overlay->set_position(4, 2) || !overlay->set_size(4, 3) || !background(*overlay, 0x00ff00) ||
            !marker->set_position(0, 7) || !marker->set_size(16, 1) || !display.refresh())
            return false;

        if (output.calls != 1 || rgb(buffer, 2, 2) != 0xff0000 || rgb(buffer, 6, 2) != 0x00ff00 || rgb(buffer, 0, 7) != 0xffff00 ||
            !display.refresh() || output.calls != 1)
            return false;

        // Hide reveals lower siblings; child is clipped to its parent at x=6.
        overlay->set_hidden(true);
        if (!display.pending() || !display.refresh() || rgb(buffer, 6, 2) != 0x0000ff || rgb(buffer, 7, 2) != 0xffffff)
            return false;

        overlay->set_hidden(false);
        if (!overlay->move_before(panel) || !display.refresh() || rgb(buffer, 6, 2) != 0x0000ff)
            return false;

        // Both old and new positions are repaired automatically.
        if (!panel->set_position(10, 1) || !display.refresh() || rgb(buffer, 2, 2) != 0xffffff || rgb(buffer, 10, 2) != 0xff0000)
            return false;
        delete panel; // Also destroys child.
        panel = nullptr;
        if (!display.refresh() || rgb(buffer, 10, 2) != 0xffffff)
            return false;

        // Local style edits invalidate without an explicit call.
        if (!background(*overlay, 0x0000ff) || !display.pending() || !display.refresh() || rgb(buffer, 4, 2) != 0x0000ff)
            return false;

        if (!overlay->set_local_style(StyleProperty::BgColor, Color::hex(0xff0000), { Part::Main, State::Pressed }) ||
            !overlay->set_state(State::Pressed) || !display.refresh() || rgb(buffer, 4, 2) != 0xff0000 ||
            !overlay->set_state(State::Default) || !overlay->set_local_style(StyleProperty::Opacity, 0) ||
            !display.refresh() || rgb(buffer, 4, 2) != 0xffffff ||
            !overlay->set_local_style(StyleProperty::Opacity, 255) || !display.refresh())
            return false;

        // Disjoint dirty areas stay separate; overlapping ones merge profitably.
        unsigned before = output.calls;

        display.invalidate({ 0, 0, 0, 0 });
        display.invalidate({ 15, 7, 15, 7 });
        if (!display.refresh() || output.calls != before + 2)
            return false;
        before = output.calls;
        display.invalidate({ 0, 0, 2, 2 });
        display.invalidate({ 1, 1, 3, 3 });
        if (!display.refresh() || output.calls != before + 1 || output.last.pixel_count() != 16)
            return false;

        // More than 32 independent requests fall back to the full screen.
        before = output.calls;
        for (int32_t i = 0; i < 33; ++i)
            display.invalidate({ i % 16, i / 16, i % 16, i / 16 });
        if (!display.refresh() || output.calls != before + 1 || output.last.pixel_count() != 128)
            return false;

        output.fail = true;
        display.invalidate({ 0, 0, 0, 0 });
        if (display.refresh() || !display.pending())
            return false;
        output.fail = false;
        return display.refresh() && !display.pending();
    }();

    delete root; // Display detaches automatically and clears on the next refresh.
    if (!passed || !display.refresh() || rgb(buffer, 4, 2) != 0 || display.pending())
        return 1;

    std::puts("display example: OK");
    return 0;
}
