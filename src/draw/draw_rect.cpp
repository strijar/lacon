/* Controlled adaptation of LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/draw/sw/lv_draw_sw_mask.c: circ_calc_aa4, circ_init/next/cont,
 * lv_draw_mask_radius and mask_mix; lv_draw_sw_fill.c / lv_draw_sw_border.c:
 * outer radius, inverse inner mask, scanline mask blending and side expansion.
 * Only radius masks are included. Local RAII replaces the global cache/registry;
 * no gradient, transform, generic mask stack or new rasterization algorithm.
 * Index tables widened to 32 bits and decision arithmetic to 64 bits. */
/*
 * MIT licence
 * Copyright (c) 2025 LVGL Kft
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the “Software”), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

#include "draw_private.hpp"
#include "draw_gradient_private.hpp"
#include "core/math.hpp"
#include <cstring>
#include <new>

namespace lacon {

namespace {

void zero(void *memory, size_t bytes) noexcept {
    std::memset(memory, 0, bytes);
}

int32_t bound(int32_t low, int64_t value, int32_t high) noexcept {
    return int32_t(value < low ? low : value > high ? high
                                                    : value);
}

uint8_t mask_mix(uint8_t current, uint8_t next) noexcept {
    if (next >= 253)
        return current;
    if (next <= 2)
        return 0;
    return uint8_t(divide_255(uint32_t(current) * next));
}

struct Circle {
    uint8_t  *cir_opa = nullptr;
    uint32_t *opa_start_on_y = nullptr;
    uint32_t *x_start_on_y = nullptr; // Second half of the same index allocation.
    Circle() noexcept = default;
    Circle(const Circle &) = delete;
    Circle &operator=(const Circle &) = delete;
    ~Circle() noexcept {
        delete[] cir_opa;
        delete[] opa_start_on_y;
    }

    bool           init(int32_t radius) noexcept;
    const uint8_t *line(int32_t y, int32_t &length, int32_t &start) const noexcept {
        length = int32_t(opa_start_on_y[y + 1] - opa_start_on_y[y]);
        start = int32_t(x_start_on_y[y]);
        return cir_opa + opa_start_on_y[y];
    }
};

void circ_init(Point *c, int64_t *tmp, int32_t radius) noexcept {
    c->x = radius;
    c->y = 0;
    *tmp = 1 - int64_t(radius);
}

bool circ_cont(const Point *c) noexcept {
    return c->y <= c->x;
}

void circ_next(Point *c, int64_t *tmp) noexcept {
    if (*tmp <= 0)
        *tmp += 2 * int64_t(c->y) + 3;
    else {
        *tmp += 2 * (int64_t(c->y) - c->x) + 5;
        --c->x;
    }
    ++c->y;
}

bool Circle::init(int32_t radius) noexcept {
    if (!radius)
        return true;

    if (size_t(radius) + 1 > size_t(-1) / (4 * sizeof(int32_t)))
        return false;
    cir_opa = new (std::nothrow) uint8_t[size_t(radius + 1) * 2] {};
    opa_start_on_y = new (std::nothrow) uint32_t[size_t(radius + 1) * 2] {};
    if (!cir_opa || !opa_start_on_y)
        return false;
    x_start_on_y = opa_start_on_y + radius + 1;

    Circle *c = this;

    /*Special case, handle manually*/
    if (radius == 1) {
        c->cir_opa[0] = 180;
        c->opa_start_on_y[0] = 0;
        c->opa_start_on_y[1] = 1;
        c->x_start_on_y[0] = 0;
        return true;
    }

    const size_t cir_xy_size = size_t(radius + 1) * 4;
    int32_t     *cir_x = new (std::nothrow) int32_t[cir_xy_size] {};

    if (!cir_x)
        return false;
    int32_t *cir_y = &cir_x[(radius + 1) * 2];

    uint32_t y_8th_cnt = 0;
    Point    cp;
    int64_t  tmp;

    circ_init(&cp, &tmp, radius * 4); /*Upscale by 4*/

    int32_t i;

    uint32_t x_int[4];
    uint32_t x_fract[4];
    int32_t  cir_size = 0;

    x_int[0] = cp.x >> 2;
    x_fract[0] = 0;

    /*Calculate an 1/8 circle*/
    while (circ_cont(&cp)) {
        /*Calculate 4 point of the circle */
        for (i = 0; i < 4; i++) {
            circ_next(&cp, &tmp);
            if (circ_cont(&cp) == false)
                break;
            x_int[i] = cp.x >> 2;
            x_fract[i] = cp.x & 0x3;
        }
        if (i != 4)
            break;

        /*All lines on the same x when downscaled*/
        if (x_int[0] == x_int[3]) {
            cir_x[cir_size] = x_int[0];
            cir_y[cir_size] = y_8th_cnt;
            c->cir_opa[cir_size] = x_fract[0] + x_fract[1] + x_fract[2] + x_fract[3];
            c->cir_opa[cir_size] *= 16;
            cir_size++;
        }
        /*Second line on new x when downscaled*/
        else if (x_int[0] != x_int[1]) {
            cir_x[cir_size] = x_int[0];
            cir_y[cir_size] = y_8th_cnt;
            c->cir_opa[cir_size] = x_fract[0];
            c->cir_opa[cir_size] *= 16;
            cir_size++;

            cir_x[cir_size] = x_int[0] - 1;
            cir_y[cir_size] = y_8th_cnt;
            c->cir_opa[cir_size] = 1 * 4 + x_fract[1] + x_fract[2] + x_fract[3];
            c->cir_opa[cir_size] *= 16;
            cir_size++;
        }
        /*Third line on new x when downscaled*/
        else if (x_int[0] != x_int[2]) {
            cir_x[cir_size] = x_int[0];
            cir_y[cir_size] = y_8th_cnt;
            c->cir_opa[cir_size] = x_fract[0] + x_fract[1];
            c->cir_opa[cir_size] *= 16;
            cir_size++;

            cir_x[cir_size] = x_int[0] - 1;
            cir_y[cir_size] = y_8th_cnt;
            c->cir_opa[cir_size] = 2 * 4 + x_fract[2] + x_fract[3];
            c->cir_opa[cir_size] *= 16;
            cir_size++;
        }
        /*Forth line on new x when downscaled*/
        else {
            cir_x[cir_size] = x_int[0];
            cir_y[cir_size] = y_8th_cnt;
            c->cir_opa[cir_size] = x_fract[0] + x_fract[1] + x_fract[2];
            c->cir_opa[cir_size] *= 16;
            cir_size++;

            cir_x[cir_size] = x_int[0] - 1;
            cir_y[cir_size] = y_8th_cnt;
            c->cir_opa[cir_size] = 3 * 4 + x_fract[3];
            c->cir_opa[cir_size] *= 16;
            cir_size++;
        }

        y_8th_cnt++;
    }

    /*The point on the 1/8 circle is special, calculate it manually*/
    int64_t mid = int64_t(radius) * 723;
    int32_t mid_int = mid >> 10;

    if (cir_x[cir_size - 1] != mid_int || cir_y[cir_size - 1] != mid_int) {
        int32_t tmp_val = mid - (int64_t(mid_int) << 10);

        if (tmp_val <= 512) {
            tmp_val = tmp_val * tmp_val * 2;
            tmp_val = tmp_val >> (10 + 6);
        } else {
            tmp_val = 1024 - tmp_val;
            tmp_val = tmp_val * tmp_val * 2;
            tmp_val = tmp_val >> (10 + 6);
            tmp_val = 15 - tmp_val;
        }

        cir_x[cir_size] = mid_int;
        cir_y[cir_size] = mid_int;
        c->cir_opa[cir_size] = tmp_val;
        c->cir_opa[cir_size] *= 16;
        cir_size++;
    }

    /*Build the second octet by mirroring the first*/
    for (i = cir_size - 2; i >= 0; i--, cir_size++) {
        cir_x[cir_size] = cir_y[i];
        cir_y[cir_size] = cir_x[i];
        c->cir_opa[cir_size] = c->cir_opa[i];
    }

    int32_t y = 0;
    i = 0;
    c->opa_start_on_y[0] = 0;
    while (i < cir_size) {
        c->opa_start_on_y[y] = i;
        c->x_start_on_y[y] = cir_x[i];
        for (; i < (int32_t) cir_size && cir_y[i] == y; i++) {
            c->x_start_on_y[y] = min(c->x_start_on_y[y], cir_x[i]);
        }
        y++;
    }

    delete[] cir_x;
    return true;
}

struct RadiusMask {
    Area    rect;
    int32_t radius = 0;
    bool    inverted = false;
    Circle  circle;
    bool    init(Area area, int32_t r, bool invert) noexcept {
        rect = area;
        inverted = invert;
        if (!rect.empty()) {
            const int64_t w = int64_t(rect.x2) - rect.x1 + 1;
            const int64_t h = int64_t(rect.y2) - rect.y1 + 1;
            radius = int32_t((w < h ? w : h) / 2);
            if (r < radius)
                radius = r;
        }
        return circle.init(radius);
    }

    void apply(uint8_t *mask_buf, int32_t abs_x, int32_t abs_y, int32_t len) const noexcept;
};

void RadiusMask::apply(uint8_t *mask_buf, int32_t abs_x, int32_t abs_y, int32_t len) const noexcept {
    const bool outer = inverted;

    if (rect.empty()) {
        if (!outer)
            std::memset(mask_buf, 0, size_t(len));
        return;
    }

    if (outer == false) {
        if (abs_y < rect.y1 || abs_y > rect.y2) {
            std::memset(mask_buf, 0, size_t(len));
            return;
        }
    } else {
        if (abs_y < rect.y1 || abs_y > rect.y2) {
            return;
        }
    }

    if ((abs_x >= rect.x1 + radius && abs_x + len <= rect.x2 - radius) ||
        (abs_y >= rect.y1 + radius && abs_y <= rect.y2 - radius)) {
        if (outer == false) {
            /*Remove the edges*/
            int64_t last = rect.x1 - abs_x;

            if (last > len) {
                std::memset(mask_buf, 0, size_t(len));
                return;
            }
            if (last >= 0) {
                zero(&mask_buf[0], last);
            }

            int64_t first = rect.x2 - abs_x + 1;

            if (first <= 0) {
                std::memset(mask_buf, 0, size_t(len));
                return;
            } else if (first < len) {
                zero(&mask_buf[first], len - first);
            }
            return;
        } else {
            int64_t first = rect.x1 - abs_x;

            if (first < 0)
                first = 0;
            if (first <= len) {
                int64_t last = rect.x2 - abs_x - first + 1;

                if (first + last > len)
                    last = len - first;
                if (last >= 0) {
                    zero(&mask_buf[first], last);
                }
            }
        }
        return;
    }

    int64_t k = rect.x1 - abs_x; /*First relevant coordinate on the of the mask*/
    int64_t w = int64_t(rect.x2) - rect.x1 + 1;
    int64_t h = int64_t(rect.y2) - rect.y1 + 1;
    abs_x -= rect.x1;
    abs_y -= rect.y1;

    int32_t aa_len;
    int32_t x_start;
    int32_t cir_y;

    if (abs_y < radius) {
        cir_y = radius - abs_y - 1;
    } else {
        cir_y = abs_y - (h - radius);
    }

    const uint8_t *aa_opa = circle.line(cir_y, aa_len, x_start);
    int64_t        cir_x_right = k + w - radius + x_start;
    int64_t        cir_x_left = k + radius - x_start - 1;
    int32_t        i;

    if (outer == false) {
        for (i = 0; i < aa_len; i++) {
            uint8_t opa = aa_opa[aa_len - i - 1];

            if (cir_x_right + i >= 0 && cir_x_right + i < len) {
                mask_buf[cir_x_right + i] = mask_mix(opa, mask_buf[cir_x_right + i]);
            }
            if (cir_x_left - i >= 0 && cir_x_left - i < len) {
                mask_buf[cir_x_left - i] = mask_mix(opa, mask_buf[cir_x_left - i]);
            }
        }

        /*Clean the right side*/
        cir_x_right = bound(0, cir_x_right + i, len);
        zero(&mask_buf[cir_x_right], len - cir_x_right);

        /*Clean the left side*/
        cir_x_left = bound(0, cir_x_left - aa_len + 1, len);
        zero(&mask_buf[0], cir_x_left);
    } else {
        for (i = 0; i < aa_len; i++) {
            uint8_t opa = 255 - (aa_opa[aa_len - 1 - i]);

            if (cir_x_right + i >= 0 && cir_x_right + i < len) {
                mask_buf[cir_x_right + i] = mask_mix(opa, mask_buf[cir_x_right + i]);
            }
            if (cir_x_left - i >= 0 && cir_x_left - i < len) {
                mask_buf[cir_x_left - i] = mask_mix(opa, mask_buf[cir_x_left - i]);
            }
        }

        int32_t clr_start = bound(0, cir_x_left + 1, len);
        int32_t clr_len = bound(0, cir_x_right - clr_start, len - clr_start);
        zero(&mask_buf[clr_start], clr_len);
    }

    return;
}

} // namespace

bool render_rounded(DrawBuffer &buffer, const Area &bounds, const DrawTask &task) noexcept {
    Area clip;


    if (!task.area.intersect(task.clip, clip))
        return true;

    const bool    border = task.type == DrawTaskType::Border;
    const int32_t radius = min(border ? task.border.radius : task.fill.radius, min(task.area.width(), task.area.height()) / 2);
    RadiusMask    outer, inner;

    if (!outer.init(task.area, radius, false))
        return false;

    if (border) {
        const int32_t  width = task.border.width;
        const unsigned sides = unsigned(task.border.sides);
        Area           area = task.area;
        area.x1 += (sides & unsigned(BorderSide::Left)) ? width : -(width + radius);
        area.x2 -= (sides & unsigned(BorderSide::Right)) ? width : -(width + radius);
        area.y1 += (sides & unsigned(BorderSide::Top)) ? width : -(width + radius);
        area.y2 -= (sides & unsigned(BorderSide::Bottom)) ? width : -(width + radius);
        if (!inner.init(area, max(radius - width, 0), true))
            return false;
    }
    auto *mask = new (std::nothrow) uint8_t[size_t(clip.width())];
    if (!mask)
        return false;

    const bool    gradient = !border && task.fill.gradient.direction() != GradientDirection::None;
    Color32      *colors = gradient ? new (std::nothrow) Color32[size_t(clip.width())] : nullptr;
    GradientState state;

    if (gradient && (!colors || !state.init(task.fill.gradient, task.area.size()))) {
        delete[] colors;
        delete[] mask;
        return false;
    }

    if (gradient)
        state.prepare();

    const bool horizontal = gradient && task.fill.gradient.direction() == GradientDirection::Horizontal;

    if (horizontal)
        state.row(clip.x1 - task.area.x1, 0, clip.width(), colors);

    const Color   color = border ? task.border.color : task.fill.color;
    const uint8_t opacity = border ? task.border.opacity : task.fill.opacity;

    for (int32_t y = clip.y1; y <= clip.y2; ++y) {
        // Fill initializes opacity before masking. Border composes both masks
        // first, then applies opacity in the blend stage, as in LVGL.
        std::memset(mask, border || opacity >= 253 ? 255 : opacity, size_t(clip.width()));
        if (border)
            inner.apply(mask, clip.x1, y, clip.width());
        outer.apply(mask, clip.x1, y, clip.width());
        if (border && opacity < 253) {
            for (int32_t x = 0; x < clip.width(); ++x)
                mask[x] = uint8_t((uint32_t(mask[x]) * opacity) >> 8);
        }
        if (gradient) {
            if (!horizontal)
                state.row(clip.x1 - task.area.x1, y - task.area.y1, clip.width(), colors);
            blend_gradient_row(buffer, bounds, clip.x1, y, mask, clip.width(), colors);
        } else {
            blend_mask_row(buffer, bounds, clip.x1, y, mask, clip.width(), color);
        }
    }
    delete[] colors;
    delete[] mask;
    return true;
}

} // namespace lacon
