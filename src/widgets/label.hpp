// LVGL Label adaptation; provenance and MIT notice: label.cpp.
#ifndef LACON_WIDGETS_LABEL_HPP
#define LACON_WIDGETS_LABEL_HPP

#include "core/object.hpp"
#include "draw/draw.hpp"

namespace lacon {

enum class LabelLongMode {
    Wrap,
    Clip
};

// Owns a UTF-8 text copy. Uses pixel/style dimensions and inherited Main styles.
// Font resources referenced by TextFont must outlive the Label and queued tasks.
// Nonnegative padding/letter spacing/line spacing in this first block.
// size_content uses intrinsic text size; no scrolling, selection, shaping, Bidi or text decorations.
class Label : public Object {
  public:
    explicit Label(Object *parent = nullptr) noexcept;
    ~Label() noexcept override;

    // nullptr means empty. Allocation failure preserves text and invalidation state.
    // A substring of text() can be passed: copying completes before old storage dies.
    bool        set_text(const char *text) noexcept;
    const char *text() const noexcept {
        return text_ ? text_ : "";
    }

    bool          set_font(const Font &font) noexcept; // Sets local Main TextFont; borrowed.
    bool          set_long_mode(LabelLongMode mode) noexcept;
    LabelLongMode long_mode() const noexcept {
        return mode_;
    }

    // Measures with current styles and content width, without changing geometry.
    // Includes padding. False on missing/invalid font, unsupported spacing or overflow.
    bool text_size(Size &result) const noexcept;

    bool on_draw(Layer &layer) const noexcept override;

  protected:
    bool measure_content(int32_t available_width, Size &result) const noexcept override;

  private:
    bool          descriptor(TextDescriptor &descriptor) const noexcept;
    bool          content_area(Area &area) const noexcept;
    char         *text_ = nullptr;
    LabelLongMode mode_ = LabelLongMode::Wrap;
};

} // namespace lacon
#endif
