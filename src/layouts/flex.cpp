/* Adapted from LVGL src/layouts/flex/lv_flex.c (e69930b22c79def511f5985b3028d56d0b7dcf79):
 * find_track_end, children_repos, place_content and iterative min/max grow clamp.
 * Child arrays become sibling traversal; grow descriptors use one checked array
 * per track. No registry, scrolling, RTL or layout events. */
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

#include "core/object.hpp"
#include "core/math.hpp"
#include <cstddef>
#include <new>

namespace lacon {

namespace {

Object *next_item(Object *item, bool reverse) noexcept {
    return reverse ? item->previous_sibling() : item->next_sibling();
}

int32_t number(const Object &object, StyleProperty property) noexcept {
    return object.style_value(property).number;
}

bool included(const Object &object) noexcept {
    return !object.hidden() && !object.ignore_layout();
}

// LVGL place_content, including single-item SpaceAround/Evenly and negative
// free space for overflowing tracks. Wide intermediates avoid signed overflow.
void place_content(int32_t place, int64_t available, int64_t used, size_t count, int64_t &start, int64_t &gap) noexcept {
    if (count <= 1 && (place == int32_t(FlexAlign::SpaceAround) || place == int32_t(FlexAlign::SpaceEvenly)))
        place = int32_t(FlexAlign::Center);

    const int64_t remaining = available - used;

    switch (FlexAlign(place)) {
        case FlexAlign::Center:
            start += remaining / 2;
            break;

        case FlexAlign::End:
            start += remaining;
            break;

        case FlexAlign::SpaceBetween:
            if (count > 1)
                gap = remaining / int64_t(count - 1);
            break;

        case FlexAlign::SpaceAround:
            gap = remaining / int64_t(count);
            start += gap / 2;
            break;

        case FlexAlign::SpaceEvenly:
            gap = remaining / int64_t(count + 1);
            start += gap;
            break;

        default:
            break;
    }
}

} // namespace

struct Object::FlexTrack {
    struct Grow {
        int32_t minimum, maximum, final_size;
        int32_t weight;
        bool    clamped;

    };

    Object *end = nullptr;
    size_t  count = 0;
    size_t  grow_count = 0;
    int64_t fixed = 0;
    int64_t grow_minimum = 0;
    int64_t cross = 0;
    Grow   *grow = nullptr;

    ~FlexTrack() noexcept {
        delete[] grow;
    }

    bool scan(Object *start, bool row, bool reverse, bool wrap, int32_t available, int32_t gap) noexcept {
        Object *item = start;

        for (; item; item = next_item(item, reverse)) {
            if (!included(*item))
                continue;

            const int32_t weight = number(*item, StyleProperty::FlexGrow);

            if (weight < 0 || weight > 255)
                return false;

            const int64_t margin_main = int64_t(number(*item, row ? StyleProperty::MarginLeft : StyleProperty::MarginTop)) +
                                        number(*item, row ? StyleProperty::MarginRight : StyleProperty::MarginBottom);
            const int64_t margin_cross = int64_t(number(*item, row ? StyleProperty::MarginTop : StyleProperty::MarginLeft)) +
                                         number(*item, row ? StyleProperty::MarginBottom : StyleProperty::MarginRight);
            int32_t extent = row ? item->width() : item->height();

            if (weight && !item->layout_length(number(*item, row ? StyleProperty::MinWidth : StyleProperty::MinHeight), row, extent))
                return false;

            const int64_t needed = extent + margin_main + (count ? gap : 0);

            // An oversized first item still occupies one track (LVGL fallback).
            if (wrap && count && fixed + grow_minimum + needed > available)
                break;
            fixed += margin_main + (count ? gap : 0);
            if (weight) {
                grow_minimum += extent;
                ++grow_count;
            } else {
                fixed += extent;
            }

            const int64_t cross_size = (row ? item->height() : item->width()) + margin_cross;

            if (cross_size > cross)
                cross = cross_size;
            ++count;
            if (fixed + grow_minimum > coord_max || cross > coord_max)
                return false;
        }
        end = item;
        return true;
    }

    bool distribute(Object *start, bool row, bool reverse, int32_t available) noexcept {
        if (!grow_count)
            return true;
        if (grow_count > size_t(PTRDIFF_MAX) / sizeof(Grow))
            return false;
        grow = new (std::nothrow) Grow[grow_count];
        if (!grow)
            return false;

        size_t index = 0;

        for (Object *item = start; item != end; item = next_item(item, reverse)) {
            if (!included(*item) || number(*item, StyleProperty::FlexGrow) == 0)
                continue;

            Grow &entry = grow[index++];

            entry.weight = number(*item, StyleProperty::FlexGrow);
            entry.clamped = false;
            if (!item->layout_length(number(*item, row ? StyleProperty::MinWidth : StyleProperty::MinHeight), row, entry.minimum) ||
                !item->layout_length(number(*item, row ? StyleProperty::MaxWidth : StyleProperty::MaxHeight), row, entry.maximum) ||
                entry.minimum > entry.maximum)
                return false;
        }

        bool reiterate = true;

        while (reiterate) {
            reiterate = false;

            int64_t weight = 0;
            int64_t remaining = int64_t(available) - fixed;

            for (size_t i = 0; i < grow_count; ++i) {
                if (grow[i].clamped)
                    remaining -= grow[i].final_size;
                else
                    weight += grow[i].weight;
            }
            for (size_t i = 0; i < grow_count; ++i) {
                Grow &entry = grow[i];

                if (entry.clamped)
                    continue;
                // LVGL consumes remaining pixels and weights in order. Clamp
                // saturated items, then redistribute the remainder in a new pass.

                const int64_t size = (remaining * entry.weight + weight / 2) / weight;

                entry.final_size = int32_t(size < entry.minimum ? entry.minimum : size > entry.maximum ? entry.maximum
                                                                                                       : size);
                if (entry.final_size != size) {
                    entry.clamped = true;
                    reiterate = true;
                }
                weight -= entry.weight;
                remaining -= entry.final_size;
            }
        }
        return true;
    }
};

bool Object::layout_flex(bool &changed) noexcept {
    const int32_t flow = number(*this, StyleProperty::FlexFlow);
    const int32_t main_place = number(*this, StyleProperty::FlexMainPlace);
    const int32_t cross_place = number(*this, StyleProperty::FlexCrossPlace);
    int32_t       track_place = number(*this, StyleProperty::FlexTrackPlace);

    if (flow < 0 || (flow & ~13) || main_place < 0 || main_place > 5 ||
        cross_place < 0 || cross_place > 2 || track_place < 0 || track_place > 5)
        return false;

    const bool    row = (flow & 1) == 0;
    const bool    reverse = (flow & 8) != 0;
    const bool    wrap = (flow & 4) && (dimension_spec(row) != size_content || flex_managed(row) || grid_managed(row));
    const int32_t available = row ? content_width() : content_height();
    const int32_t cross_available = row ? content_height() : content_width();
    const int32_t item_gap = number(*this, row ? StyleProperty::PadColumn : StyleProperty::PadRow);
    const int32_t track_gap = number(*this, row ? StyleProperty::PadRow : StyleProperty::PadColumn);
    const int64_t origin_x = int64_t(coords_.x1) + number(*this, StyleProperty::PadLeft) - scroll_.x;
    const int64_t origin_y = int64_t(coords_.y1) + number(*this, StyleProperty::PadTop) - scroll_.y;
    Object       *first = reverse ? last_child_ : first_child_;

    if (dimension_spec(!row) == size_content && !flex_managed(!row) && !grid_managed(!row))
        track_place = int32_t(FlexAlign::Start);

    size_t  tracks = 0;
    int64_t total_cross = 0;

    for (Object *start = first; start;) {
        FlexTrack track;

        if (!track.scan(start, row, reverse, wrap, available, item_gap))
            return false;
        if (track.count) {
            total_cross += track.cross + (tracks ? track_gap : 0);
            ++tracks;
            if (total_cross > coord_max)
                return false;
        }
        start = track.end;
    }

    int64_t cross_position = 0, extra_track_gap = 0;

    if (tracks)
        place_content(track_place, cross_available, total_cross, tracks, cross_position, extra_track_gap);

    for (Object *start = first; start;) {
        FlexTrack track;

        if (!track.scan(start, row, reverse, wrap, available, item_gap) ||
            !track.distribute(start, row, reverse, available))
            return false;

        int64_t main_position = 0, extra_item_gap = 0;

        if (track.count)
            place_content(main_place, available, track.grow_count ? available : track.fixed, track.count, main_position, extra_item_gap);

        size_t grow_index = 0;

        for (Object *item = start; item != track.end; item = next_item(item, reverse)) {
            if (!included(*item))
                continue;
            if (number(*item, StyleProperty::FlexGrow)) {
                const int32_t extent = track.grow[grow_index++].final_size;

                if (extent != (row ? item->width() : item->height())) {
                    if (!item->apply_size(row ? extent : item->width(), row ? item->height() : extent))
                        return false;
                    changed = true;
                }
            }

            const int32_t main_start = number(*item, row ? StyleProperty::MarginLeft : StyleProperty::MarginTop);
            const int32_t main_end = number(*item, row ? StyleProperty::MarginRight : StyleProperty::MarginBottom);
            const int32_t cross_start = number(*item, row ? StyleProperty::MarginTop : StyleProperty::MarginLeft);
            const int32_t cross_end = number(*item, row ? StyleProperty::MarginBottom : StyleProperty::MarginRight);
            const int32_t item_cross = row ? item->height() : item->width();
            int64_t       offset = cross_start;

            if (cross_place == int32_t(FlexAlign::Center))
                offset = (((track.cross + 1) & ~int64_t(1)) - item_cross) / 2 + (int64_t(cross_start) - cross_end) / 2;
            else if (cross_place == int32_t(FlexAlign::End))
                offset = track.cross - item_cross - cross_end;

            const int64_t x = origin_x + (row ? main_position + main_start : cross_position + offset);
            const int64_t y = origin_y + (row ? cross_position + offset : main_position + main_start);

            if (x < coord_min || x > coord_max || y < coord_min || y > coord_max)
                return false;
            if (x != item->coords_.x1 || y != item->coords_.y1) {
                if (!item->apply_position(int32_t(x), int32_t(y)))
                    return false;
                changed = true;
            }
            main_position += (row ? item->width() : item->height()) + int64_t(item_gap) + extra_item_gap + main_start + main_end;
        }
        start = track.end;
        cross_position += track.cross + track_gap + extra_track_gap;
    }
    return true;
}

} // namespace lacon
