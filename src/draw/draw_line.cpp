/* Adapted from LVGL 9.5 e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/draw/sw/lv_draw_sw_line.c (draw_line_skew and width correction),
 * src/draw/sw/lv_draw_sw_mask.c (line_points_init, line/flat/steep masks).
 * Four stack masks, widened arithmetic, existing Lacon pixel blending.
 * No mask registry, radius cache, angle/fade/map masks or dash/cap features. */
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
#include "core/math.hpp"
#include <cstring>
#include <new>

namespace lacon {

namespace {

enum class MaskSide { Left,
                      Right,
                      Top,
                      Bottom };

enum class MaskResult { Full,
                        Transparent,
                        Changed };

struct LineMask {
    Point    origo;
    MaskSide side;
    int64_t  xy_steep = 0, yx_steep = 0, steep = 0, spx = 0;
    bool     flat = false, inv = false;
};

int64_t absolute(int64_t value) noexcept {
    return value < 0 ? -value : value;
}

void zero(uint8_t *buffer, int64_t length) noexcept {
    std::memset(buffer, 0, size_t(length));
}

uint8_t mask_mix(uint8_t current, uint8_t value) noexcept {
    if (value >= 253)
        return current;

    if (value <= 2)
        return 0;

    return uint8_t(divide_255(uint32_t(current) * value));
}

static MaskResult line_mask_flat(uint8_t *mask_buf, int64_t abs_x, int64_t abs_y, int64_t len, LineMask *p) noexcept;
static MaskResult line_mask_steep(uint8_t *mask_buf, int64_t abs_x, int64_t abs_y, int64_t len, LineMask *p) noexcept;

void init_mask(LineMask *param, int64_t p1x, int64_t p1y, int64_t p2x, int64_t p2y, MaskSide side) noexcept {
    *param = {};

    if (p1y == p2y && side == MaskSide::Bottom) {
        p1y--;
        p2y--;
    }

    if (p1y > p2y) {
        int64_t t;

        t = p2x;
        p2x = p1x;
        p1x = t;

        t = p2y;
        p2y = p1y;
        p1y = t;
    }

    param->side = side;

    param->origo = { int32_t(p1x), int32_t(p1y) };
    param->flat = (absolute(p2x - p1x) > absolute(p2y - p1y)) ? 1 : 0;
    param->yx_steep = 0;
    param->xy_steep = 0;

    int64_t dx = p2x - p1x;
    int64_t dy = p2y - p1y;

    if (param->flat) {
        /*Normalize the steep. Delta x should be relative to delta x = 1024*/

        int64_t m;

        if (dx) {
            m = (1L << 20) / dx; /*m is multiplier to normalize y (upscaled by 1024)*/

            param->yx_steep = (m * dy) >> 10;
        }

        if (dy) {
            m = (1L << 20) / dy; /*m is multiplier to normalize x (upscaled by 1024)*/

            param->xy_steep = (m * dx) >> 10;
        }
        param->steep = param->yx_steep;
    } else {
        /*Normalize the steep. Delta y should be relative to delta x = 1024*/

        int64_t m;

        if (dy) {
            m = (1L << 20) / dy; /*m is multiplier to normalize x (upscaled by 1024)*/

            param->xy_steep = (m * dx) >> 10;
        }

        if (dx) {
            m = (1L << 20) / dx; /*m is multiplier to normalize x (upscaled by 1024)*/

            param->yx_steep = (m * dy) >> 10;
        }
        param->steep = param->xy_steep;
    }

    if (param->side == MaskSide::Left)
        param->inv = 0;
    else if (param->side == MaskSide::Right)
        param->inv = 1;
    else if (param->side == MaskSide::Top) {
        if (param->steep > 0)
            param->inv = 1;
        else
            param->inv = 0;
    } else if (param->side == MaskSide::Bottom) {
        if (param->steep > 0)
            param->inv = 0;
        else
            param->inv = 1;
    }

    param->spx = param->steep >> 2;
    if (param->steep < 0)
        param->spx = -param->spx;
}

static MaskResult apply_mask(uint8_t *mask_buf, int64_t abs_x, int64_t abs_y, int64_t len, LineMask *p) noexcept {
    /*Make to points relative to the vertex*/

    abs_y -= p->origo.y;
    abs_x -= p->origo.x;

    /*Handle special cases*/

    if (p->steep == 0) {
        /*Horizontal*/

        if (p->flat) {
            /*Non sense: Can't be on the right/left of a horizontal line*/

            if (p->side == MaskSide::Left ||
                p->side == MaskSide::Right)
                return MaskResult::Full;
            else if (p->side == MaskSide::Top && abs_y < 0)
                return MaskResult::Full;
            else if (p->side == MaskSide::Bottom && abs_y > 0)
                return MaskResult::Full;
            else {
                return MaskResult::Transparent;
            }
        }

        /*Vertical*/

        else {
            /*Non sense: Can't be on the top/bottom of a vertical line*/

            if (p->side == MaskSide::Top ||
                p->side == MaskSide::Bottom)
                return MaskResult::Full;
            else if (p->side == MaskSide::Right && abs_x > 0)
                return MaskResult::Full;
            else if (p->side == MaskSide::Left) {
                if (abs_x + len < 0)
                    return MaskResult::Full;
                else {
                    int64_t k = -abs_x;

                    if (k < 0)
                        return MaskResult::Transparent;
                    if (k >= 0 && k < len)
                        zero(&mask_buf[k], len - k);
                    return MaskResult::Changed;
                }
            } else {
                if (abs_x + len < 0)
                    return MaskResult::Transparent;
                else {
                    int64_t k = -abs_x;

                    if (k < 0)
                        k = 0;
                    if (k >= len)
                        return MaskResult::Transparent;
                    else if (k >= 0 && k < len)
                        zero(&mask_buf[0], k);
                    return MaskResult::Changed;
                }
            }
        }
    }

    MaskResult res;

    if (p->flat) {
        res = line_mask_flat(mask_buf, abs_x, abs_y, len, p);
    } else {
        res = line_mask_steep(mask_buf, abs_x, abs_y, len, p);
    }

    return res;
}

static MaskResult line_mask_flat(uint8_t *mask_buf, int64_t abs_x, int64_t abs_y, int64_t len, LineMask *p) noexcept {
    int64_t y_at_x;

    y_at_x = (p->yx_steep * abs_x) >> 10;

    if (p->yx_steep > 0) {
        if (y_at_x > abs_y) {
            if (p->inv) {
                return MaskResult::Full;
            } else {
                return MaskResult::Transparent;
            }
        }
    } else {
        if (y_at_x < abs_y) {
            if (p->inv) {
                return MaskResult::Full;
            } else {
                return MaskResult::Transparent;
            }
        }
    }

    /*At the end of the mask if the limit line is smaller than the mask's y.
     *Then the mask is in the "good" area*/

    y_at_x = (p->yx_steep * (abs_x + len)) >> 10;
    if (p->yx_steep > 0) {
        if (y_at_x < abs_y) {
            if (p->inv) {
                return MaskResult::Transparent;
            } else {
                return MaskResult::Full;
            }
        }
    } else {
        if (y_at_x > abs_y) {
            if (p->inv) {
                return MaskResult::Transparent;
            } else {
                return MaskResult::Full;
            }
        }
    }

    int64_t xe;

    if (p->yx_steep > 0)
        xe = ((abs_y * 256) * p->xy_steep) >> 10;
    else
        xe = (((abs_y + 1) * 256) * p->xy_steep) >> 10;

    int64_t xei = xe >> 8;
    int64_t xef = xe & 0xFF;

    int64_t px_h;

    if (xef == 0)
        px_h = 255;
    else
        px_h = 255 - (((255 - xef) * p->spx) >> 8);

    int64_t k = xei - abs_x;
    uint8_t m;

    if (xef) {
        if (k >= 0 && k < len) {
            m = 255 - (((255 - xef) * (255 - px_h)) >> 9);
            if (p->inv)
                m = 255 - m;
            mask_buf[k] = mask_mix(mask_buf[k], m);
        }
        k++;
    }

    while (px_h > p->spx) {
        if (k >= 0 && k < len) {
            m = px_h - (p->spx >> 1);
            if (p->inv)
                m = 255 - m;
            mask_buf[k] = mask_mix(mask_buf[k], m);
        }
        px_h -= p->spx;
        k++;
        if (k >= len)
            break;
    }

    if (k < len && k >= 0) {
        int64_t x_inters = (px_h * p->xy_steep) >> 10;

        m = (x_inters * px_h) >> 9;
        if (p->yx_steep < 0)
            m = 255 - m;
        if (p->inv)
            m = 255 - m;
        mask_buf[k] = mask_mix(mask_buf[k], m);
    }

    if (p->inv) {
        k = xei - abs_x;
        if (k > len) {
            return MaskResult::Transparent;
        }
        if (k >= 0) {
            zero(&mask_buf[0], k);
        }
    } else {
        k++;
        if (k < 0) {
            return MaskResult::Transparent;
        }
        if (k < len) {
            zero(&mask_buf[k], len - k);
        }
    }

    return MaskResult::Changed;
}

static MaskResult line_mask_steep(uint8_t *mask_buf, int64_t abs_x, int64_t abs_y, int64_t len, LineMask *p) noexcept {
    int64_t k;
    int64_t x_at_y;

    /*At the beginning of the mask if the limit line is greater than the mask's y.
     *Then the mask is in the "wrong" area*/

    x_at_y = (p->xy_steep * abs_y) >> 10;
    if (p->xy_steep > 0)
        x_at_y++;
    if (x_at_y < abs_x) {
        if (p->inv) {
            return MaskResult::Full;
        } else {
            return MaskResult::Transparent;
        }
    }

    /*At the end of the mask if the limit line is smaller than the mask's y.
     *Then the mask is in the "good" area*/

    x_at_y = (p->xy_steep * abs_y) >> 10;
    if (x_at_y > abs_x + len) {
        if (p->inv) {
            return MaskResult::Transparent;
        } else {
            return MaskResult::Full;
        }
    }

    /*X start*/

    int64_t xs = ((abs_y * 256) * p->xy_steep) >> 10;
    int64_t xsi = xs >> 8;
    int64_t xsf = xs & 0xFF;

    /*X end*/

    int64_t xe = (((abs_y + 1) * 256) * p->xy_steep) >> 10;
    int64_t xei = xe >> 8;
    int64_t xef = xe & 0xFF;

    uint8_t m;

    k = xsi - abs_x;
    if (xsi != xei && (p->xy_steep < 0 && xsf == 0)) {
        xsf = 0xFF;
        xsi = xei;
        k--;
    }

    if (xsi == xei) {
        if (k >= 0 && k < len) {
            m = (xsf + xef) >> 1;
            if (p->inv)
                m = 255 - m;
            mask_buf[k] = mask_mix(mask_buf[k], m);
        }
        k++;

        if (p->inv) {
            k = xsi - abs_x;
            if (k >= len) {
                return MaskResult::Transparent;
            }
            if (k >= 0)
                zero(&mask_buf[0], k);

        } else {
            if (k > len)
                k = len;
            if (k == 0)
                return MaskResult::Transparent;
            else if (k > 0)
                zero(&mask_buf[k], len - k);
        }

    } else {
        int64_t y_inters;

        if (p->xy_steep < 0) {
            y_inters = (xsf * (-p->yx_steep)) >> 10;
            if (k >= 0 && k < len) {
                m = (y_inters * xsf) >> 9;
                if (p->inv)
                    m = 255 - m;
                mask_buf[k] = mask_mix(mask_buf[k], m);
            }
            k--;

            int64_t x_inters = ((255 - y_inters) * (-p->xy_steep)) >> 10;

            if (k >= 0 && k < len) {
                m = 255 - (((255 - y_inters) * x_inters) >> 9);
                if (p->inv)
                    m = 255 - m;
                mask_buf[k] = mask_mix(mask_buf[k], m);
            }

            k += 2;

            if (p->inv) {
                k = xsi - abs_x - 1;

                if (k > len)
                    k = len;
                else if (k > 0)
                    zero(&mask_buf[0], k);

            } else {
                if (k > len)
                    return MaskResult::Full;
                if (k >= 0)
                    zero(&mask_buf[k], len - k);
            }

        } else {
            y_inters = ((255 - xsf) * p->yx_steep) >> 10;
            if (k >= 0 && k < len) {
                m = 255 - ((y_inters * (255 - xsf)) >> 9);
                if (p->inv)
                    m = 255 - m;
                mask_buf[k] = mask_mix(mask_buf[k], m);
            }

            k++;

            int64_t x_inters = ((255 - y_inters) * p->xy_steep) >> 10;

            if (k >= 0 && k < len) {
                m = ((255 - y_inters) * x_inters) >> 9;
                if (p->inv)
                    m = 255 - m;
                mask_buf[k] = mask_mix(mask_buf[k], m);
            }
            k++;

            if (p->inv) {
                k = xsi - abs_x;
                if (k > len)
                    return MaskResult::Transparent;
                if (k >= 0)
                    zero(&mask_buf[0], k);

            } else {
                if (k > len)
                    k = len;
                if (k == 0)
                    return MaskResult::Transparent;
                else if (k > 0)
                    zero(&mask_buf[k], len - k);
            }
        }
    }

    return MaskResult::Changed;
}

} // namespace

// LVGL corrects thickness by slope before constructing the two side masks.

int32_t skew_line_width(const LineDescriptor &descriptor) noexcept {
    static constexpr uint8_t correction[] = {
        128,
        128,
        128,
        129,
        129,
        130,
        130,
        131,
        132,
        133,
        134,
        135,
        137,
        138,
        140,
        141,
        143,
        145,
        147,
        149,
        151,
        153,
        155,
        158,
        160,
        162,
        165,
        167,
        170,
        173,
        175,
        178,
        181
    };

    const int64_t  dx = absolute(int64_t(descriptor.end.x) - descriptor.start.x);
    const int64_t  dy = absolute(int64_t(descriptor.end.y) - descriptor.start.y);

    const unsigned index = unsigned((dx > dy ? dy * 32 / dx : dx * 32 / dy));

    return int32_t((int64_t(descriptor.width) * correction[index] + 63) >> 7);
}

bool render_skew_line(DrawBuffer &buffer, const Area &bounds, const DrawTask &task) noexcept {
    Area clip;

    if (!task.area.intersect(task.clip, clip))
        return true;

    const LineDescriptor &line = task.line;

    const Point           p1 = line.start.y < line.end.y ? line.start : line.end;
    const Point           p2 = line.start.y < line.end.y ? line.end : line.start;
    const int64_t         dx = int64_t(p2.x) - p1.x, dy = int64_t(p2.y) - p1.y;
    const bool            flat = absolute(dx) > dy;
    const int64_t         width = skew_line_width(line);
    const int64_t         half0 = width >> 1, half1 = half0 + (width & 1);

    LineMask              masks[4];

    if (flat) {
        const int64_t left = dx > 0 ? -half0 : half1;
        const int64_t right = dx > 0 ? half1 : -half0;

        init_mask(&masks[0], p1.x, p1.y + left, p2.x, p2.y + left, MaskSide::Left);
        init_mask(&masks[1], p1.x, p1.y + right, p2.x, p2.y + right, MaskSide::Right);
    } else {
        init_mask(&masks[0], p1.x + half1, p1.y, p2.x + half1, p2.y, MaskSide::Left);
        init_mask(&masks[1], p1.x - half0, p1.y, p2.x - half0, p2.y, MaskSide::Right);
    }

    // Perpendicular masks clip both ends, matching LVGL raw_end == false.

    init_mask(&masks[2], p1.x, p1.y, p1.x - dy, p1.y + dx, MaskSide::Bottom);
    init_mask(&masks[3], p2.x, p2.y, p2.x - dy, p2.y + dx, MaskSide::Top);

    // LVGL's flat-mask early exits use rounded slopes and depend on the span.
    // Evaluate the original masks over a fixed raster span, then crop blending:
    // partial invalidation must not change the coverage of an existing pixel.

    const int32_t mask_width = task.area.width();
    const int32_t offset = clip.x1 - task.area.x1;
    auto         *mask = new (std::nothrow) uint8_t[size_t(mask_width)];

    if (!mask)
        return false;

    for (int32_t y = clip.y1; y <= clip.y2; ++y) {
        std::memset(mask, 255, size_t(mask_width));

        bool transparent = false;

        for (LineMask &edge : masks) {
            if (apply_mask(mask, task.area.x1, y, mask_width, &edge) == MaskResult::Transparent) {
                transparent = true;
                break;
            }
        }

        if (transparent)
            continue;

        // Apply global opacity after the geometric masks, as in LVGL blending.

        if (line.opacity < 253) {
            for (int32_t x = 0; x < clip.width(); ++x)
                mask[offset + x] = uint8_t(uint32_t(mask[offset + x]) * line.opacity >> 8);
        }

        blend_mask_row(buffer, bounds, clip.x1, y, mask + offset, clip.width(), line.color);
    }

    delete[] mask;
    return true;
}

} // namespace lacon
