/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/widgets/label/lv_label.c (owned text, long modes, draw descriptor),
 * src/core/lv_obj_draw.c and lv_obj_pos.c (styles and content coordinates).
 * Retains Wrap/Clip and explicit geometry, without animation or content sizing. */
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

#include "label.hpp"
#include "core/math.hpp"
#include "draw/draw_label_private.hpp"
#include <cstring>
#include <new>

namespace lacon {

Label::Label(Object *parent) noexcept
    : Object(parent) {
    set_clickable(false);
}

Label::~Label() noexcept {
    delete[] text_;
}

bool Label::set_text(const char *text) noexcept {
    if (!text)
        text = "";

    char *copy = nullptr;

    if (*text) {
        const std::size_t size = std::strlen(text);

        if (size >= std::size_t(PTRDIFF_MAX))
            return false;
        copy = new (std::nothrow) char[size + 1];
        if (!copy)
            return false;
        std::memcpy(copy, text, size + 1);
    }
    delete[] text_;
    text_ = copy;
    invalidate();
    return true;
}

bool Label::set_font(const Font &font) noexcept {
    return font.valid() && set_local_style(StyleProperty::TextFont, &font);
}

bool Label::set_long_mode(LabelLongMode mode) noexcept {
    if (mode != LabelLongMode::Wrap && mode != LabelLongMode::Clip)
        return false;

    if (mode_ != mode) {
        mode_ = mode;
        invalidate();
    }
    return true;
}

bool Label::descriptor(TextDescriptor &d) const noexcept {
    d.text = text();
    d.font = static_cast<const Font *>(style_value(StyleProperty::TextFont).pointer);
    d.color = style_value(StyleProperty::TextColor).color;
    d.opacity = uint8_t(clamp(style_value(StyleProperty::TextOpacity).number, 0, 255));

    const uint8_t opacity = draw_opacity();

    if (opacity < 253)
        d.opacity = uint8_t((uint32_t(d.opacity) * opacity) >> 8);
    d.letter_space = style_value(StyleProperty::TextLetterSpace).number;
    d.line_space = style_value(StyleProperty::TextLineSpace).number;

    const int32_t align = style_value(StyleProperty::TextAlign).number;

    if (align < 0 || align > int32_t(TextAlign::Right))
        return false;
    d.align = static_cast<TextAlign>(align);
    d.wrap = mode_ == LabelLongMode::Wrap;
    return text_descriptor_valid(d);
}

bool Label::content_area(Area &content) const noexcept {
    const int32_t left = style_value(StyleProperty::PadLeft).number;
    const int32_t top = style_value(StyleProperty::PadTop).number;
    const int32_t right = style_value(StyleProperty::PadRight).number;
    const int32_t bottom = style_value(StyleProperty::PadBottom).number;

    if (left < 0 || top < 0 || right < 0 || bottom < 0 ||
        left > coord_max || top > coord_max || right > coord_max || bottom > coord_max)
        return false;

    const Area    a = area();

    const int64_t x1 = int64_t(a.x1) + left, y1 = int64_t(a.y1) + top;
    const int64_t x2 = int64_t(a.x2) - right, y2 = int64_t(a.y2) - bottom;

    if (x2 < x1 || y2 < y1) {
        content = {};
        return true;
    }
    // Nonnegative padding only shrinks valid Object coordinates.
    content = { int32_t(x1), int32_t(y1), int32_t(x2), int32_t(y2) };
    return true;
}

bool Label::text_size(Size &result) const noexcept {
    TextDescriptor d;

    Area           content;

    Size           size;

    if (!descriptor(d) || !content_area(content))
        return false;

    const int64_t available = int64_t(width()) - style_value(StyleProperty::PadLeft).number - style_value(StyleProperty::PadRight).number;

    if (!measure_text(d, available > 0 ? int32_t(available) : 0, size))
        return false;

    const int64_t width = int64_t(size.width) + style_value(StyleProperty::PadLeft).number + style_value(StyleProperty::PadRight).number;
    const int64_t height = int64_t(size.height) + style_value(StyleProperty::PadTop).number + style_value(StyleProperty::PadBottom).number;

    if (width > coord_max || height > coord_max)
        return false;
    result = { int32_t(width), int32_t(height) };
    return true;
}

// LVGL LV_EVENT_GET_SELF_SIZE: intrinsic text size; layout adds the padding.
bool Label::measure_content(int32_t available_width, Size &result) const noexcept {
    TextDescriptor d;

    if (!descriptor(d))
        return false;
    return measure_text(d, available_width, result);
}

bool Label::on_draw(Layer &layer) const noexcept {
    if (!Object::on_draw(layer))
        return false;

    if (!*text())
        return true;

    TextDescriptor d;

    Area           content;

    if (!content_area(content))
        return false;

    if (content.empty())
        return true;
    return descriptor(d) && layer.text(content, d);
}

} // namespace lacon
