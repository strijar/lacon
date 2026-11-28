/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/core/lv_obj_pos.c (invalidation/visibility), lv_obj_draw.c (background descriptor),
 * lv_obj_style.c (lv_obj_get_style_opa_recursive). */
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

#include "object.hpp"
#include "display/display.hpp"
#include "core/math.hpp"

namespace lacon {

Display *Object::display() const noexcept {
    const Object *root = this;

    while (root->parent_)
        root = root->parent_;

    return root->display_;
}

void Object::invalidate() const noexcept {
    const_cast<Object *>(this)->mark_layout_dirty();
    Area          clipped = coords_;
    const Object *object = this;

    while (object) {
        if (object->hidden_ || !clipped.intersect(object->coords_, clipped))
            return;

        if (!object->parent_) {
            if (object->display_)
                object->display_->invalidate(clipped);
            return;
        }
        object = object->parent_;
    }
}

void Object::set_hidden(bool hidden) noexcept {
    if (hidden_ == hidden)
        return;

    invalidate();
    hidden_ = hidden;
    invalidate();
}

uint8_t Object::draw_opacity() const noexcept {
    uint8_t result = 255;

    for (const Object *object = this; object; object = object->parent_) {
        const int32_t opacity = clamp(object->style_value(StyleProperty::Opacity).number, 0, 255);

        if (opacity <= 2)
            return 0;

        if (opacity < 253)
            result = uint8_t((uint32_t(result) * uint32_t(opacity)) >> 8);
    }

    return result <= 2 ? 0 : result;
}

bool Object::on_draw(Layer &layer) const noexcept {
    FillDescriptor descriptor;
    const uint8_t  opacity = draw_opacity();

    descriptor.color = style_value(StyleProperty::BgColor).color;
    descriptor.opacity = uint8_t(clamp(style_value(StyleProperty::BgOpacity).number, 0, 255));
    if (opacity < 253)
        descriptor.opacity = uint8_t((uint32_t(descriptor.opacity) * opacity) >> 8);

    return layer.fill(coords_, descriptor);
}

} // namespace lacon
