#include "common/sdl_app.hpp"
#include "core/math.hpp"
#include "widgets/button.hpp"
#include "widgets/label.hpp"
#include "draw/draw.hpp"
#include <cstdio>
#include <new>

using namespace lacon;
using P = StyleProperty;

class Window : public Object {
  public:
    explicit Window(const Font &font) noexcept {
        if (!set_size(840, 570) || !set_local_style(P::BgColor, Color::hex(0x101923)) ||
            !set_local_style(P::BgOpacity, 255) || !set_local_style(P::TextFont, &font) ||
            !set_local_style(P::TextColor, Color::hex(0xffffff)))
            return;

        if (!caption(*this, "LVGL lines: angle / thickness / opacity / clipping", 20, 12, 800) ||
            !caption(*this, "1 px / both endpoint orders", 20, 55, 380) ||
            !caption(*this, "8 px / perpendicular ends", 440, 55, 380) ||
            !caption(*this, "Polyline: point array / one task", 20, 300, 380) ||
            !caption(*this, "Segments crossing the clip", 440, 300, 380))
            return;

        auto *button = new (std::nothrow) Button(this);

        if (!button || !button->set_position(20, 510) || !button->set_size(800, 44) ||
            !button->set_local_style(P::BgColor, Color::hex(0x285780)) ||
            !button->set_local_style(P::BgOpacity, 255) || !button->set_local_style(P::Radius, 10) ||
            !caption(*button, "Click / Enter: toggle line opacity", 14, 9, 760) ||
            !button->add_event_handler<&Window::toggle>(EventCode::Clicked, this))
            return;
        ready_ = update_layout();
    }

    bool ready() const noexcept {
        return ready_;
    }

  protected:
    bool on_draw(Layer &layer) const noexcept override {
        if (!Object::on_draw(layer))
            return false;

        const Point origin = absolute_position();

        const Area saved = layer.clip();
        const Area panels[] = {
            {20,   90,  399, 279},
            { 440, 90,  819, 279},
            { 20,  335, 399, 484},
            { 440, 335, 819, 484}
        };
        FillDescriptor   fill;
        BorderDescriptor border;

        fill.color = Color::hex(0x192a3b);
        border.color = Color::hex(0x436079);

        for (unsigned index = 0; index < 4; ++index) {
            Area panel = panels[index];
            Area clip;

            panel.move(origin.x, origin.y);
            if (!layer.fill(panel, fill) || !layer.border(panel, border))
                return false;
            if (!saved.intersect(panel, clip))
                continue;
            if (!layer.set_clip(clip))
                return false;

            bool ok = true;

            if (index < 2) {
                const Point center { panel.x1 + 190, panel.y1 + 95 };

                for (int32_t angle = 0; angle < 360 && ok; angle += 30) {
                    Point end { center.x + cos_degrees(angle) * 165 / trigo_one,
                                center.y + sin_degrees(angle) * 80 / trigo_one };

                    // Alternating directions exercise both input endpoint orders.

                    ok = angle % 60 ? segment(layer, center, end, index ? 8 : 1, 0x52c9ee)
                                    : segment(layer, end, center, index ? 8 : 1, 0xffc557);
                }
            } else if (index == 2) {
                const int32_t heights[] = { 125, 118, 123, 80, 12, 104, 99, 70, 110, 42, 117, 120 };

                Point          points[12];
                LineDescriptor line;

                for (unsigned i = 0; i < 12; ++i)
                    points[i] = { panel.x1 + int32_t(i) * 33 + 8, panel.y1 + heights[i] };

                line.width = 2;
                line.color = Color::hex(0xffc557);
                line.opacity = opacity_;
                ok = layer.polyline(points, 12, line);
            } else {
                for (int32_t i = 0; i < 5 && ok; ++i)
                    ok = segment(layer, { panel.x1 - 60, panel.y1 - 30 + i * 36 }, { panel.x2 + 60, panel.y2 - 90 + i * 36 }, 1 + i * 3, 0x65d6ad);
            }

            layer.set_clip(saved);
            if (!ok)
                return false;
        }
        return true;
    }

  private:
    bool segment(Layer &layer, Point start, Point end, int32_t width, uint32_t rgb) const noexcept {
        LineDescriptor line;

        line.start = start;
        line.end = end;
        line.width = width;
        line.color = Color::hex(rgb);
        line.opacity = opacity_;
        return layer.line(line);
    }

    static bool caption(Object &parent, const char *text, int32_t x, int32_t y, int32_t width) noexcept {
        auto *label = new (std::nothrow) Label(&parent);

        return label && label->set_text(text) && label->set_position(x, y) && label->set_size(width, 28);
    }

    void toggle(Event &) noexcept {
        opacity_ = opacity_ == 255 ? 110 : 255;
        invalidate();
    }

    uint8_t opacity_ = 255;
    bool    ready_ = false;
};

int main(int argc, char **argv) {
    examples::SdlOptions options;

    if (!examples::parse_sdl_options(argc, argv, options))
        return 1;

    Font   font(options.font_path, 17);
    Window root(font);

    if (!font.valid() || !root.ready())
        return 1;

    const int result = examples::run_sdl(root, "Lacon / Lines", 840, 570, options.frame_limit);

    if (result)
        return result;
    std::puts("lines SDL example: OK");
    return 0;
}
