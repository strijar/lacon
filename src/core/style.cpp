/* Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/misc/lv_style.h, lv_style.c; src/core/lv_obj_style.h, lv_obj_style.c. */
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

#include "style.hpp"
#include "area.hpp"

#include <new>

namespace lacon {

static uint32_t property_group(StyleProperty property) noexcept {
    const uint32_t group = uint8_t(property) >> 2;

    return uint32_t(1) << (group > 30 ? 31 : group);
}

StyleValueType style_property_type(StyleProperty property) noexcept {
    switch (property) {
        case StyleProperty::GridColumnAlign:
        case StyleProperty::GridRowAlign:
        case StyleProperty::GridCellColumnPosition:
        case StyleProperty::GridCellColumnSpan:
        case StyleProperty::GridCellXAlign:
        case StyleProperty::GridCellRowPosition:
        case StyleProperty::GridCellRowSpan:
        case StyleProperty::GridCellYAlign:
        case StyleProperty::Layout:
        case StyleProperty::FlexFlow:
        case StyleProperty::FlexMainPlace:
        case StyleProperty::FlexCrossPlace:
        case StyleProperty::FlexTrackPlace:
        case StyleProperty::FlexGrow:
        case StyleProperty::Width:
        case StyleProperty::Height:
        case StyleProperty::TransformWidth:
        case StyleProperty::TransformHeight:
        case StyleProperty::MinWidth:
        case StyleProperty::MaxWidth:
        case StyleProperty::MinHeight:
        case StyleProperty::MaxHeight:
        case StyleProperty::TranslateX:
        case StyleProperty::TranslateY:
        case StyleProperty::X:
        case StyleProperty::Y:
        case StyleProperty::Align:
        case StyleProperty::PadTop:
        case StyleProperty::PadBottom:
        case StyleProperty::PadLeft:
        case StyleProperty::PadRight:
        case StyleProperty::PadRow:
        case StyleProperty::PadColumn:
        case StyleProperty::MarginTop:
        case StyleProperty::MarginBottom:
        case StyleProperty::MarginLeft:
        case StyleProperty::MarginRight:
        case StyleProperty::BgGradientDirection:
        case StyleProperty::BgMainOpacity:
        case StyleProperty::BgGradientOpacity:
        case StyleProperty::BgMainStop:
        case StyleProperty::BgGradientStop:
        case StyleProperty::BgImageOpacity:
        case StyleProperty::BgImageRecolorOpacity:
        case StyleProperty::BgImageTiled:
        case StyleProperty::BorderWidth:
        case StyleProperty::BorderOpacity:
        case StyleProperty::BorderPost:
        case StyleProperty::BorderSide:
        case StyleProperty::OutlineWidth:
        case StyleProperty::OutlineOpacity:
        case StyleProperty::OutlinePad:
        case StyleProperty::BgOpacity:
        case StyleProperty::ShadowWidth:
        case StyleProperty::LineWidth:
        case StyleProperty::ArcWidth:
        case StyleProperty::ImageRecolorOpacity:
        case StyleProperty::ImageOpacity:
        case StyleProperty::ShadowOpacity:
        case StyleProperty::LineOpacity:
        case StyleProperty::ArcOpacity:
        case StyleProperty::TextOpacity:
        case StyleProperty::ShadowOffsetX:
        case StyleProperty::ShadowOffsetY:
        case StyleProperty::ShadowSpread:
        case StyleProperty::LineDashWidth:
        case StyleProperty::TextAlign:
        case StyleProperty::TextLetterSpace:
        case StyleProperty::TextLineSpace:
        case StyleProperty::LineDashGap:
        case StyleProperty::LineRounded:
        case StyleProperty::TextDecor:
        case StyleProperty::ArcRounded:
        case StyleProperty::Opacity:
        case StyleProperty::LayeredOpacity:
        case StyleProperty::Radius:
        case StyleProperty::BlendMode:
        case StyleProperty::ClipCorner:
        case StyleProperty::BaseDirection:
        case StyleProperty::RecolorOpacity:
        case StyleProperty::TransformScaleX:
        case StyleProperty::TransformScaleY:
        case StyleProperty::TransformPivotX:
        case StyleProperty::TransformPivotY:
        case StyleProperty::TransformRotation:
        case StyleProperty::TransformSkewX:
        case StyleProperty::TransformSkewY:
            return StyleValueType::Number;

        case StyleProperty::BgGradientColor:
        case StyleProperty::BgImageRecolor:
        case StyleProperty::BorderColor:
        case StyleProperty::OutlineColor:
        case StyleProperty::BgColor:
        case StyleProperty::ShadowColor:
        case StyleProperty::ImageRecolor:
        case StyleProperty::LineColor:
        case StyleProperty::ArcColor:
        case StyleProperty::TextColor:
        case StyleProperty::Recolor:
            return StyleValueType::Color;

        case StyleProperty::GridColumnDescriptor:
        case StyleProperty::GridRowDescriptor:
        case StyleProperty::BgGradient:
        case StyleProperty::BgImageSource:
        case StyleProperty::TextFont:
        case StyleProperty::ArcImageSource:
        case StyleProperty::BitmapMaskSource:
            return StyleValueType::Pointer;

        default:
            return StyleValueType::Invalid;
    }
}

StylePropertyFlag style_property_flags(StyleProperty property) noexcept {
    using Flag = StylePropertyFlag;
    switch (property) {
        case StyleProperty::GridColumnAlign:
        case StyleProperty::GridRowAlign:
        case StyleProperty::GridCellColumnPosition:
        case StyleProperty::GridCellColumnSpan:
        case StyleProperty::GridCellXAlign:
        case StyleProperty::GridCellRowPosition:
        case StyleProperty::GridCellRowSpan:
        case StyleProperty::GridCellYAlign:
        case StyleProperty::GridColumnDescriptor:
        case StyleProperty::GridRowDescriptor:
        case StyleProperty::Layout:
        case StyleProperty::FlexFlow:
        case StyleProperty::FlexMainPlace:
        case StyleProperty::FlexCrossPlace:
        case StyleProperty::FlexTrackPlace:
        case StyleProperty::Width:
        case StyleProperty::Height:
        case StyleProperty::MinWidth:
        case StyleProperty::MaxWidth:
        case StyleProperty::MinHeight:
        case StyleProperty::MaxHeight:
        case StyleProperty::X:
        case StyleProperty::Y:
        case StyleProperty::Align:
        case StyleProperty::BorderWidth:
            return Flag::LayoutUpdate;

        case StyleProperty::TransformWidth:
        case StyleProperty::TransformHeight:
            return Flag::ExtDrawUpdate | Flag::Transform;

        case StyleProperty::TranslateX:
        case StyleProperty::TranslateY:
        case StyleProperty::FlexGrow:
            return Flag::LayoutUpdate | Flag::ParentLayoutUpdate;

        case StyleProperty::PadTop:
        case StyleProperty::PadBottom:
        case StyleProperty::PadLeft:
        case StyleProperty::PadRight:
        case StyleProperty::PadRow:
        case StyleProperty::PadColumn:
        case StyleProperty::MarginTop:
        case StyleProperty::MarginBottom:
        case StyleProperty::MarginLeft:
        case StyleProperty::MarginRight:
            return Flag::ExtDrawUpdate | Flag::LayoutUpdate;

        case StyleProperty::BgImageSource:
        case StyleProperty::OutlineWidth:
        case StyleProperty::OutlineOpacity:
        case StyleProperty::OutlinePad:
        case StyleProperty::ShadowWidth:
        case StyleProperty::LineWidth:
        case StyleProperty::ArcWidth:
        case StyleProperty::ShadowOpacity:
        case StyleProperty::ShadowOffsetX:
        case StyleProperty::ShadowOffsetY:
        case StyleProperty::ShadowSpread:
            return Flag::ExtDrawUpdate;

        case StyleProperty::TextFont:
        case StyleProperty::TextAlign:
        case StyleProperty::TextLetterSpace:
        case StyleProperty::TextLineSpace:
        case StyleProperty::BaseDirection:
            return Flag::Inheritable | Flag::LayoutUpdate;

        case StyleProperty::TextOpacity:
        case StyleProperty::TextColor:
        case StyleProperty::TextDecor:
            return Flag::Inheritable;

        case StyleProperty::LayeredOpacity:
        case StyleProperty::BitmapMaskSource:
        case StyleProperty::BlendMode:
            return Flag::LayerUpdate;

        case StyleProperty::TransformScaleX:
        case StyleProperty::TransformScaleY:
        case StyleProperty::TransformRotation:
        case StyleProperty::TransformSkewX:
        case StyleProperty::TransformSkewY:
            return Flag::ExtDrawUpdate | Flag::LayerUpdate | Flag::Transform;

        default:
            return Flag::None;
    }
}

StyleValue style_default_value(StyleProperty property) noexcept {
    switch (property) {
        case StyleProperty::GridCellColumnSpan:
        case StyleProperty::GridCellRowSpan:
            return StyleValue(int32_t(1));

        case StyleProperty::TransformScaleX:
        case StyleProperty::TransformScaleY:
            return StyleValue(int32_t(256));

        case StyleProperty::MaxWidth:
        case StyleProperty::MaxHeight:
            return StyleValue(coord_max);

        case StyleProperty::BgColor:
            return StyleValue(Color::hex(0xffffff));

        case StyleProperty::BorderSide:
            return StyleValue(int32_t(BorderSide::Full));

        case StyleProperty::Opacity:
        case StyleProperty::LayeredOpacity:
        case StyleProperty::BorderOpacity:
        case StyleProperty::TextOpacity:
        case StyleProperty::ImageOpacity:
        case StyleProperty::BgGradientOpacity:
        case StyleProperty::BgMainOpacity:
        case StyleProperty::BgImageOpacity:
        case StyleProperty::OutlineOpacity:
        case StyleProperty::LineOpacity:
        case StyleProperty::ArcOpacity:
        case StyleProperty::ShadowOpacity:
        case StyleProperty::BgGradientStop:
            return StyleValue(int32_t(255));

        default:
            switch (style_property_type(property)) {
                case StyleValueType::Pointer:
                    return StyleValue(static_cast<const void *>(nullptr));

                case StyleValueType::Color:
                    return StyleValue(Color {});

                default:
                    return StyleValue(int32_t(0));
            }
    }
}

Style::~Style() noexcept {
    reset();
}

StyleProperty *Style::properties() noexcept {
    return reinterpret_cast<StyleProperty *>(values_ + count_);
}

const StyleProperty *Style::properties() const noexcept {
    return reinterpret_cast<const StyleProperty *>(values_ + count_);
}

bool Style::set(StyleProperty property, int32_t value) noexcept {
    return style_property_type(property) == StyleValueType::Number && set_value(property, StyleValue(value));
}

bool Style::set(StyleProperty property, Color value) noexcept {
    return style_property_type(property) == StyleValueType::Color && set_value(property, StyleValue(value));
}

bool Style::set(StyleProperty property, const void *value) noexcept {
    return style_property_type(property) == StyleValueType::Pointer && set_value(property, StyleValue(value));
}

bool Style::set_value(StyleProperty property, StyleValue value) noexcept {
    for (uint8_t i = 0; i < count_; ++i) {
        if (properties()[i] == property) {
            values_[i] = value;
            return true;
        }
    }

    // LVGL reserves 255 for constant styles; keep the same mutable limit.
    if (count_ == 254)
        return false;

    const unsigned new_count = unsigned(count_) + 1;
    auto          *values = static_cast<StyleValue *>(::operator new(new_count * (sizeof(StyleValue) + sizeof(StyleProperty)), std::nothrow));

    if (!values)
        return false;

    auto *props = reinterpret_cast<StyleProperty *>(values + new_count);

    for (uint8_t i = 0; i < count_; ++i) {
        new (&values[i]) StyleValue(values_[i]);
        new (&props[i]) StyleProperty(properties()[i]);
    }

    new (&values[count_]) StyleValue(value);
    new (&props[count_]) StyleProperty(property);

    ::operator delete(values_);
    values_ = values;
    count_ = uint8_t(new_count);
    groups_ |= property_group(property);

    return true;
}

bool Style::get(StyleProperty property, StyleValue &value) const noexcept {
    if (!(groups_ & property_group(property)))
        return false;

    for (uint8_t i = 0; i < count_; ++i) {
        if (properties()[i] == property) {
            value = values_[i];
            return true;
        }
    }

    return false;
}

bool Style::remove(StyleProperty property) noexcept {
    unsigned index = 0;

    while (index < count_ && properties()[index] != property)
        ++index;

    if (index == count_)
        return false;

    if (count_ == 1) {
        reset();
        return true;
    }

    const unsigned new_count = unsigned(count_) - 1;
    auto          *values = static_cast<StyleValue *>(::operator new(new_count * (sizeof(StyleValue) + sizeof(StyleProperty)), std::nothrow));

    if (!values)
        return false;

    auto    *props = reinterpret_cast<StyleProperty *>(values + new_count);
    uint32_t groups = 0;
    unsigned dest = 0;

    for (unsigned i = 0; i < count_; ++i) {
        if (i == index)
            continue;

        new (&values[dest]) StyleValue(values_[i]);
        new (&props[dest]) StyleProperty(properties()[i]);
        groups |= property_group(props[dest]);
        ++dest;
    }

    ::operator delete(values_);
    values_ = values;
    count_ = uint8_t(new_count);
    groups_ = groups;

    return true;
}

void Style::reset() noexcept {
    ::operator delete(values_);
    values_ = nullptr;
    groups_ = 0;
    count_ = 0;
}

} // namespace lacon
