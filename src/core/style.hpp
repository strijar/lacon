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

#ifndef LACON_CORE_STYLE_HPP
#define LACON_CORE_STYLE_HPP

#include "color.hpp"

namespace lacon {

// Numeric masks and property IDs retain LVGL 9.5 ordering and grouping.

enum class State : uint16_t {
    Default = 0,
    Alt = 1 << 0,
    Checked = 1 << 2,
    Focused = 1 << 3,
    FocusKey = 1 << 4,
    Edited = 1 << 5,
    Hovered = 1 << 6,
    Pressed = 1 << 7,
    Scrolled = 1 << 8,
    Disabled = 1 << 9,
    User1 = 1 << 12,
    User2 = 1 << 13,
    User3 = 1 << 14,
    User4 = 1 << 15,
    Any = 0xffff // Removal wildcard only.
};

constexpr State operator|(State a, State b) noexcept {
    return State(uint16_t(a) | uint16_t(b));
}

constexpr State operator&(State a, State b) noexcept {
    return State(uint16_t(a) & uint16_t(b));
}

enum class Part : uint8_t {
    Main = 0,
    Scrollbar = 1,
    Indicator = 2,
    Knob = 3,
    Selected = 4,
    Items = 5,
    Cursor = 6,
    CustomFirst = 8, // Values 8..14 are available to custom widgets.
    Any = 15         // Removal wildcard only.
};

struct StyleSelector {
    Part  part = Part::Main;
    State state = State::Default;
};

enum class StyleProperty : uint8_t {
    Invalid = 0,
    Width = 1,
    Height = 2,
    TransformWidth = 4,
    TransformHeight = 5,
    MinWidth = 8,
    MaxWidth = 9,
    MinHeight = 10,
    MaxHeight = 11,
    TranslateX = 12,
    TranslateY = 13,
    X = 16,
    Y = 17,
    Align = 18,
    PadTop = 24,
    PadBottom = 25,
    PadLeft = 26,
    PadRight = 27,
    PadRow = 29,
    PadColumn = 30,
    MarginTop = 32,
    MarginBottom = 33,
    MarginLeft = 34,
    MarginRight = 35,
    BgGradient = 40,
    BgGradientDirection = 41,
    BgMainOpacity = 42,
    BgGradientOpacity = 43,
    BgGradientColor = 44,
    BgMainStop = 45,
    BgGradientStop = 46,
    BgImageSource = 48,
    BgImageOpacity = 49,
    BgImageRecolorOpacity = 50,
    BgImageTiled = 51,
    BgImageRecolor = 52,
    BorderWidth = 56,
    BorderColor = 57,
    BorderOpacity = 58,
    BorderPost = 59,
    BorderSide = 60,
    OutlineWidth = 64,
    OutlineColor = 65,
    OutlineOpacity = 66,
    OutlinePad = 67,
    BgOpacity = 72,
    BgColor = 73,
    ShadowWidth = 74,
    LineWidth = 75,
    ArcWidth = 76,
    TextFont = 77,
    ImageRecolorOpacity = 78,
    ImageOpacity = 80,
    ShadowOpacity = 81,
    LineOpacity = 82,
    ArcOpacity = 83,
    TextOpacity = 84,
    ShadowColor = 88,
    ImageRecolor = 89,
    LineColor = 90,
    ArcColor = 91,
    TextColor = 92,
    ArcImageSource = 96,
    ShadowOffsetX = 97,
    ShadowOffsetY = 98,
    ShadowSpread = 99,
    LineDashWidth = 100,
    TextAlign = 101,
    TextLetterSpace = 102,
    TextLineSpace = 103,
    LineDashGap = 104,
    LineRounded = 105,
    TextDecor = 110,
    ArcRounded = 111,
    Opacity = 112,
    LayeredOpacity = 113,
    Radius = 120,
    BitmapMaskSource = 121,
    BlendMode = 122,
    ClipCorner = 128,
    BaseDirection = 129,
    Recolor = 130,
    RecolorOpacity = 131,
    Layout = 132,
    TransformScaleX = 152,
    TransformScaleY = 153,
    TransformPivotX = 154,
    TransformPivotY = 155,
    TransformRotation = 156,
    TransformSkewX = 157,
    TransformSkewY = 158,
    FlexFlow = 160,
    FlexMainPlace = 161,
    FlexCrossPlace = 162,
    FlexTrackPlace = 163,
    FlexGrow = 164,
    GridColumnDescriptor = 165,
    GridRowDescriptor = 166,
    GridColumnAlign = 168,
    GridRowAlign = 169,
    GridCellColumnPosition = 170,
    GridCellColumnSpan = 171,
    GridCellXAlign = 172,
    GridCellRowPosition = 173,
    GridCellRowSpan = 174,
    GridCellYAlign = 175,
};

// LVGL layout, flex and grid values.

enum class Layout : uint8_t { None,
                              Flex,
                              Grid };
enum class FlexFlow : uint8_t {
    Row = 0,
    Column = 1,
    RowWrap = 4,
    ColumnWrap = 5,
    RowReverse = 8,
    ColumnReverse = 9,
    RowWrapReverse = 12,
    ColumnWrapReverse = 13
};
enum class FlexAlign : uint8_t { Start,
                                 End,
                                 Center,
                                 SpaceEvenly,
                                 SpaceAround,
                                 SpaceBetween };

enum class GridAlign : uint8_t { Start,
                                 Center,
                                 End,
                                 Stretch,
                                 SpaceEvenly,
                                 SpaceAround,
                                 SpaceBetween };

// Descriptor arrays end with grid_template_last, as in LVGL lv_grid.h.
// Track values are pixels, grid_content or grid_fr(1..99); percentages are invalid.

constexpr int32_t grid_content = ((1 << 29) - 1) - 101;
constexpr int32_t grid_template_last = (1 << 29) - 1;
constexpr int32_t grid_fr(uint8_t weight) noexcept {
    return grid_template_last - 100 + weight;
}

enum class StyleValueType : uint8_t {
    Invalid,
    Number,
    Color,
    Pointer
};

// The property determines the active member (style_property_type).
// Pointer values are borrowed; resources must outlive every use of the style.

union StyleValue {
    int32_t     number;
    Color       color;
    const void *pointer;

    StyleValue() noexcept
        : number(0) {
    }

    explicit StyleValue(int32_t value) noexcept
        : number(value) {
    }

    explicit StyleValue(Color value) noexcept
        : color(value) {
    }

    explicit StyleValue(const void *value) noexcept
        : pointer(value) {
    }
};

// LVGL metadata, retained for consumers of property changes; no refresh engine here.

enum class StylePropertyFlag : uint8_t {
    None = 0,
    Inheritable = 1,
    ExtDrawUpdate = 2,
    LayoutUpdate = 4,
    ParentLayoutUpdate = 8,
    LayerUpdate = 16,
    Transform = 32
};

constexpr StylePropertyFlag operator|(StylePropertyFlag a, StylePropertyFlag b) noexcept {
    return StylePropertyFlag(uint8_t(a) | uint8_t(b));
}

StyleValueType    style_property_type(StyleProperty property) noexcept;
StylePropertyFlag style_property_flags(StyleProperty property) noexcept;

// Invalid property returns number 0. TextFont borrows const Font*; nullptr default means no font selected.

StyleValue style_default_value(StyleProperty property) noexcept;

// Values for the corresponding numeric properties; combine masks with integer OR.

enum class BorderSide : uint8_t {
    None = 0,
    Bottom = 1,
    Top = 2,
    Left = 4,
    Right = 8,
    Full = 15,
    Internal = 16
};

enum class GradientDirection : uint8_t {
    None,
    Vertical,
    Horizontal,
    Linear,
    Radial,
    Conical
};

enum class TextAlign : uint8_t {
    Auto,
    Left,
    Center,
    Right
};

enum class TextDecoration : uint8_t {
    None = 0,
    Underline = 1,
    Strikethrough = 2
};

enum class BaseDirection : uint8_t {
    LeftToRight,
    RightToLeft,
    Auto
};

enum class BlendMode : uint8_t {
    Normal,
    Additive,
    Subtractive,
    Multiply,
    Difference
};

class Object;
class Gradient;

// One compact allocation: values followed by byte-sized property IDs.
// Shared Style must outlive attached Objects; it cannot be copied or moved.
// Mutation is immediately visible to subsequent property queries. Single thread.

class Style {
  public:
    Style() noexcept = default;
    ~Style() noexcept;
    Style(const Style &) = delete;
    Style &operator=(const Style &) = delete;
    Style(Style &&) = delete;
    Style &operator=(Style &&) = delete;

    // Numeric domains follow LVGL: opacity/stops 0..255, scales 256 = 100%,
    // rotation/skew in tenths of a degree, other dimensions in pixels.
    // The caller supplies valid numeric ranges and matching pointer resources.
    // Wrong property/type or allocation failure: false, previous values unchanged.
    // Adding/removing properties allocates. Updating an existing one does not.

    bool set(StyleProperty property, int32_t value) noexcept;
    bool set(StyleProperty property, Color value) noexcept;
    bool set(StyleProperty property, const void *value) noexcept;

    // Borrowed descriptor; keep it alive until replacement/reset/destruction.
    bool set_gradient(const Gradient *gradient) noexcept {
        return set(StyleProperty::BgGradient, gradient);
    }

    bool remove(StyleProperty property) noexcept;
    void reset() noexcept;

    // No default/inheritance here; false leaves value unchanged.

    bool get(StyleProperty property, StyleValue &value) const noexcept;

    uint8_t size() const noexcept {
        return count_;
    }

  private:
    friend class Object;

    bool                 set_value(StyleProperty property, StyleValue value) noexcept;
    StyleProperty       *properties() noexcept;
    const StyleProperty *properties() const noexcept;

    StyleValue *values_ = nullptr;
    uint32_t    groups_ = 0;
    uint8_t     count_ = 0;
};

} // namespace lacon

#endif // LACON_CORE_STYLE_HPP
