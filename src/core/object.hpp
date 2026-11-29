#ifndef LACON_CORE_OBJECT_HPP
#define LACON_CORE_OBJECT_HPP

#include "event.hpp"
#include "area.hpp"
#include "style.hpp"
#include "gradient.hpp"

namespace lacon {

class Group;
class Display;
class Layer;
class PointerInput;

// Axis masks follow LVGL lv_dir_t. Only these four combinations are supported.

enum class ScrollDirection : uint8_t { None = 0,
                                       Horizontal = 3,
                                       Vertical = 12,
                                       Both = 15 };

// Optional service hook, not an application event. Borrowed by one Object.
// Must outlive the registration or unregister before destruction. Notification
// must only invalidate native state: no Object access, events, tree mutation,
// Python calls or release of application-owned resources. No exceptions.

class ObjectDestructionObserver {
  public:
    virtual ~ObjectDestructionObserver() noexcept = default;
    virtual void object_destroyed() noexcept = 0;
};

class Object {
  public:
    // Родитель владеет детьми. Дети создаются только отдельным new
    // (не на стеке, не как поля других объектов и не через new[]).
    // Рекомендуется new (std::nothrow) с проверкой результата.
    // Корень может иметь автоматическое время жизни. Конструктор не выделяет память.

    explicit Object(Object *parent = nullptr) noexcept;

    // Удаляет поддерево и исключает объект из списка родителя.
    // Деструкторы не отправляют события, не вызывают прикладные обработчики
    // и не меняют другие узлы дерева самостоятельно.

    virtual ~Object() noexcept;

    Object(const Object &) = delete;
    Object &operator=(const Object &) = delete;

    Object(Object &&) = delete;
    Object &operator=(Object &&) = delete;

    // No allocation. Only one observer; another observer is rejected unchanged.
    // Called once at entry to Object's base destructor, after derived destruction
    // and before children. No callbacks/reentry are allowed from derived destructors.

    bool observe_destruction(ObjectDestructionObserver &observer) noexcept;
    void unobserve_destruction(ObjectDestructionObserver &observer) noexcept;

    // Указатели не передают владение и действуют до удаления объекта.

    Object       *parent() noexcept;
    const Object *parent() const noexcept;

    Object       *first_child() noexcept;
    const Object *first_child() const noexcept;

    Object       *last_child() noexcept;
    const Object *last_child() const noexcept;

    Object       *next_sibling() noexcept;
    const Object *next_sibling() const noexcept;

    Object       *previous_sibling() noexcept;
    const Object *previous_sibling() const noexcept;

    // Перестановка только внутри списка детей одного родителя.
    // nullptr означает конец списка; перед собой — успех без изменений.
    // Нет родителя или sibling имеет другого родителя — false без изменений.

    bool move_before(Object *sibling) noexcept;

    // Pixel baseline geometry, applied immediately; style X/Y/Width/Height and
    // Layout may override it at update_layout(). Old/new areas are invalidated.
    // New objects have size 0x0 and relative position (0, 0).
    // False leaves the whole tree unchanged: invalid size/position or any
    // descendant would exceed coord_min..coord_max. Zero sizes are allowed.

    bool set_position(int32_t x, int32_t y) noexcept;
    bool set_absolute_position(int32_t x, int32_t y) noexcept;
    bool set_size(int32_t width, int32_t height) noexcept;

    Point   position() const noexcept; // Logical content position, independent of parent's scroll; absolute for root.
    Point   absolute_position() const noexcept;
    Size    size() const noexcept;
    int32_t width() const noexcept;
    int32_t height() const noexcept;
    Area    area() const noexcept; // Absolute inclusive bounds, returned by value.

    // Translation only, no clipping. Input points are in the plain pixel range.

    Point local_to_absolute(Point point) const noexcept;
    Point absolute_to_local(Point point) const noexcept;

    // Style dimensions accept pixels, percent(n), size_content. Deferred until
    // update_layout/Display refresh/input. Root percentages have no reference
    // and cause update_layout to fail. Limits use the same dimension encoding.

    bool set_width(int32_t value) noexcept;
    bool set_height(int32_t value) noexcept;
    bool set_layout(Layout layout) noexcept;
    bool set_flex_flow(FlexFlow flow) noexcept; // Also enables Flex.
    bool set_flex_grow(uint8_t grow) noexcept;

    // Configure FlexMainPlace/CrossPlace/TrackPlace via set_local_style/Style.
    // Cross alignment accepts Start/End/Center only.

    // Borrowed, nonempty sentinel-terminated arrays must outlive every style use.
    // Direct array mutations require invalidate(). No copies or ownership transfer.
    // Compound setters apply properties in order: allocation failure can leave
    // earlier properties set, as with set_flex_flow; callers may retry.

    bool set_grid_template(const int32_t *columns, const int32_t *rows) noexcept;
    bool set_grid_cell(GridAlign x_align, int32_t column, int32_t column_span, GridAlign y_align, int32_t row, int32_t row_span) noexcept;

    // Track alignment via GridColumnAlign/GridRowAlign: all except Stretch.
    // Cell alignment: Start/Center/End/Stretch. Zero span excludes positioning.
    // As in LVGL Grid, Stretch overrides the axis size, including min/max limits.
    // Track CONTENT measures current single-span children (without their margins).
    // Cyclic CONTENT/stretch/percentage dependencies can fail to converge.

    int32_t content_width() const noexcept;
    int32_t content_height() const noexcept;
    void    mark_layout_dirty() noexcept;

    // Resolve the whole root, children first as in LVGL. False on allocation,
    // invalid geometry/style or nonconvergence (64 passes); tree remains valid,
    // may contain partially updated geometry, remains dirty for retry. No events.

    bool update_layout() noexcept;
    void set_ignore_layout(bool ignore) noexcept;
    bool ignore_layout() const noexcept {
        return ignore_layout_;
    }

    // Scrolling moves children; intrinsic widgets also offset their own drawing.
    // Input is opt-in (None by default). Programmatic scrolling ignores this mask.

    bool            set_scroll_direction(ScrollDirection direction) noexcept;
    ScrollDirection scroll_direction() const noexcept {
        return scroll_direction_;
    }

    int32_t scroll_x() const noexcept {
        return scroll_.x;
    }

    int32_t scroll_y() const noexcept {
        return scroll_.y;
    }

    // Maximum offsets from current child and intrinsic content geometry. Call update_layout first
    // for fresh bounds. Hidden children are excluded, ignore_layout children are not.

    Size scroll_extent() const noexcept;

    // Bounded, synchronous. Positive scroll_to reveals content to the right/bottom.
    // scroll_by follows LVGL: positive delta moves content right/down (reduces offset).
    // Returns false on layout/coordinate error, reentry into an ongoing scroll_to/
    // scroll_by or Scroll callback, or deletion during an event. No access to this is safe after a deleting callback.
    // ScrollBegin -> Scroll (if moved) -> ScrollEnd, param=nullptr; no-op emits nothing.
    // Callbacks can change the tree; bounds are rechecked after ScrollBegin.
    // ScrollEnd completes the operation and may start a new scroll.

    bool scroll_to(int32_t x, int32_t y) noexcept;
    bool scroll_by(int32_t dx, int32_t dy) noexcept;

    // Auto scrollbars use Part::Scrollbar Width, BgColor/BgOpacity and padding.
    // Width or opacity zero hides them. They are drawn after children, not interactive.
    // Layout readjusts offsets after content shrink, without callbacks during layout.

    // Unique (code, callback, context). Null callback/duplicate/allocation failure => false.
    // Context is borrowed. Independent receivers must unsubscribe before destruction.
    // A parent receiver may own the source children: destruction of the entire tree
    // needs no unsubscribe, provided destructors never dispatch events.
    // Active callbacks (including nested calls) must not access a destroyed receiver.
    // Added callbacks are visible to the next/nested pass (from on_event: this pass).
    // Removal takes effect immediately; false means the registration was absent.

    bool add_event_handler(EventCode code, EventCallback callback, void *context = nullptr) noexcept;
    bool remove_event_handler(EventCode code, EventCallback callback, void *context = nullptr) noexcept;

    // Use the same receiver static type for add/remove: it identifies the thunk.

    template <auto Method, class T>

    bool add_event_handler(EventCode code, T *receiver) noexcept {
        return receiver && add_event_handler(code, &event_thunk<Method, T>, receiver);
    }

    template <auto Method, class T>

    bool remove_event_handler(EventCode code, T *receiver) noexcept {
        return receiver && remove_event_handler(code, &event_thunk<Method, T>, receiver);
    }

    // on_event(), затем callbacks в порядке регистрации. Сам обход не аллоцирует.
    // true: цель жива, даже если вызван stop(); false: цель уничтожена.
    // delete из обработчика допустим только для динамического объекта.
    // После удаления this/предка немедленно вернуться, не обращаясь к объекту;
    // локальные RAII-деструкторы тоже не должны обращаться к нему.
    // После потенциально удаляющего вызова проверять свой Event::stopped().
    // Это не гарантирует жизнь других объектов или сохранённых указателей.

    bool send_event(EventCode code, void *param = nullptr) noexcept;

    // Shared styles are borrowed and must outlive this Object or be detached first.
    // Newest shared attachment wins equal-state ties; locals win those ties.
    // Reattaching the same style/selector moves it to the newest position.
    // Up to 63 attachments (including locals), as in LVGL. False on invalid
    // selector, capacity/allocation failure; existing attachments unchanged.

    bool add_style(const Style &style, StyleSelector selector = {}) noexcept;

    // nullptr matches all styles. Any part/state are removal wildcards only.
    // Removes owned local styles too; returns number of removed attachments.

    uint8_t remove_style(const Style *style = nullptr, StyleSelector selector = { Part::Any, State::Any }) noexcept;

    // One owned local Style per exact selector, created on first assignment.
    // Set/remove can allocate; false leaves previous values unchanged.

    // Borrowed, like shared Style. nullptr restores the shorthand gradient.

    bool set_gradient(const Gradient *gradient, StyleSelector selector = {}) noexcept {
        return set_local_style(StyleProperty::BgGradient, gradient, selector);
    }

    bool set_local_style(StyleProperty property, int32_t value, StyleSelector selector = {}) noexcept;
    bool set_local_style(StyleProperty property, Color value, StyleSelector selector = {}) noexcept;
    bool set_local_style(StyleProperty property, const void *value, StyleSelector selector = {}) noexcept;
    bool remove_local_style(StyleProperty property, StyleSelector selector = {}) noexcept;
    bool get_local_style(StyleProperty property, StyleValue &value, StyleSelector selector = {}) const noexcept;

    // Required states must be a subset of state(); the largest numeric mask wins.
    // Inherited properties: requested part -> own Main -> ancestors' Main.
    // Each ancestor uses its own state. No allocation or callbacks during lookup.
    // find_style_value excludes defaults; false leaves value unchanged.

    bool       find_style_value(StyleProperty property, StyleValue &value, Part part = Part::Main) const noexcept;
    StyleValue style_value(StyleProperty property, Part part = Part::Main) const noexcept;

    State state() const noexcept {
        return state_;
    }

    bool set_state(State state) noexcept; // Rejects reserved bits/Any without changes.

    // Local style/attachment/state changes invalidate visible bounds automatically.
    // Shared Style changes affecting drawing extents require invalidation before
    // and after mutation, or a full Display::invalidate() afterward.
    // invalidate() also requests layout, including changes to shared styles.

    // Invalidate visible bounds, clipped by ancestors; no allocation.
    // Call after custom drawing data or directly shared Style changes.

    Area draw_bounds() const noexcept; // Own drawing extent, including widget decorations.
    void invalidate() const noexcept;
    void set_hidden(bool hidden) noexcept;
    bool hidden() const noexcept {
        return hidden_;
    }

    // Input hit-test eligibility. Plain Objects are clickable, Labels are not.
    // Does not hide the object or exclude its children from hit testing.

    void set_clickable(bool clickable) noexcept {
        clickable_ = clickable;
    }

    bool clickable() const noexcept {
        return clickable_;
    }

    Group *group() const noexcept {
        return group_;
    }
    virtual bool focusable() const noexcept {
        return false;
    } // Default group eligibility for application setup.

    Display *display() const noexcept; // Borrowed, found through the root.

    // Framework hooks; applications dispatch through send_event()/Display.
    // Public to permit generated bindings to call the qualified base method.
    // Derived overrides call Object::on_event to retain Pressed/Released/PressLost
    // and ScrollBegin/ScrollEnd state changes before application callbacks. Other state bits are preserved.

    virtual void on_event(Event &event) noexcept;

    // Main drawing before children. Default draws Main background/radius/border.
    // BorderPost is drawn by Display after children. Radius does not clip children.
    // Only enqueue drawing within current clip; false propagates allocation failure.
    // No tree/style/geometry mutation, events or deletion during draw/flush.
    // Derived classes call Object::on_draw explicitly if they want its background.

    virtual bool on_draw(Layer &layer) const noexcept;

  protected:
    // Enqueue a styled rectangle part (background and border, ignoring BorderPost).

    bool background_gradient(Gradient &gradient, Part part, State state) const noexcept;
    bool draw_part(Layer &layer, const Area &bounds, Part part) const noexcept;

    // Resolve a virtual part state without mutating the Object during drawing.

    StyleValue style_value_for_state(StyleProperty property, Part part, State state) const noexcept;

    // Opt-in intrinsic scrolling, corresponding to LVGL self_size. Widgets that
    // override this hook must subtract scroll_x/y when drawing their content.

    virtual Size scroll_content_size() const noexcept {
        return {};
    }

    bool scroll_dispatching() const noexcept {
        return scroll_dispatching_;
    }

    // Native widget hooks, following LVGL ext_draw_size, PRESS_LOCK and scroll chain.
    // Pure queries: no events, mutation or deletion. Children still clip to area().

    virtual int32_t extra_draw_size() const noexcept {
        return 0;
    }

    // LVGL CLICK_FOCUSABLE: screen keyboards retain the editing field's focus.

    virtual bool click_focusable() const noexcept {
        return true;
    }

    virtual bool press_locked() const noexcept {
        return false;
    }

    virtual ScrollDirection scroll_chain_direction() const noexcept {
        return ScrollDirection::Both;
    }

    // Intrinsic content only, without padding. No tree mutation, events or
    // deletion; not a Python override point. Width constrains wrapped text.

    virtual bool measure_content(int32_t available_width, Size &result) const noexcept;
    int32_t      content_space(BorderSide side) const noexcept; // Border + padding; -1 on invalid style.
    uint8_t      draw_opacity() const noexcept;                 // LVGL recursive ordinary Opacity, not group opacity.

  private:
    template <auto Method, class T>

    static void event_thunk(Event &event, void *context) {
        (static_cast<T *>(context)->*Method)(event);
    }

    friend class Group;
    friend class Display;
    friend class PointerInput;

    struct EventList;
    struct StyleEntry;

    void release_styles() noexcept;
    bool insert_style(const Style *style, StyleSelector selector, bool local) noexcept;
    bool set_local_style_value(StyleProperty property, StyleValue value, StyleSelector selector) noexcept;
    bool find_style_core(StyleProperty property, StyleValue &value, Part part, State state) const noexcept;
    bool find_style_for_state(StyleProperty property, StyleValue &value, Part part, State state) const noexcept;

    void release_event_handlers() noexcept;

    // Исключает из списка, сохраняя parent_ для последующей вставки.

    void unlink_from_siblings() noexcept;

    bool can_move_by(int32_t dx, int32_t dy) const noexcept;
    void move_by(int32_t dx, int32_t dy) noexcept;

    bool            apply_scroll(int32_t x, int32_t y) noexcept;
    bool            scroll_step(int32_t dx, int32_t dy) noexcept;
    bool            readjust_scroll_tree(bool &changed) noexcept;
    bool            draw_border(Layer &layer) const noexcept;
    bool            draw_scrollbars(Layer &layer) const noexcept;
    Point           scroll_;
    ScrollDirection scroll_direction_ = ScrollDirection::None;
    bool            scroll_dispatching_ = false;

    bool    apply_position(int32_t x, int32_t y) noexcept;
    bool    apply_size(int32_t width, int32_t height) noexcept;
    bool    layout_pass(bool &changed) noexcept;
    bool    layout_flex(bool &changed) noexcept;
    bool    layout_grid(bool &changed) noexcept;
    bool    grid_item() const noexcept;
    bool    grid_managed(bool horizontal) const noexcept;
    bool    layout_length(int32_t value, bool horizontal, int32_t &result) const noexcept;
    bool    layout_content(bool horizontal, int32_t &result) const noexcept;
    int32_t dimension_spec(bool horizontal) const noexcept;
    bool    flex_managed(bool horizontal) const noexcept;
    struct FlexTrack;
    Point requested_position_;
    Size  requested_size_;
    bool  layout_dirty_ = true;
    bool  layout_running_ = false;
    bool  ignore_layout_ = false;
    bool  width_percent_ = false;
    bool  height_percent_ = false;

    ObjectDestructionObserver *destruction_observer_ = nullptr;
    Object                    *parent_;
    Object                    *first_child_;
    Object                    *last_child_;
    Object                    *previous_sibling_;
    Object                    *next_sibling_;
    EventList                 *event_list_;
    Area                       coords_;
    StyleEntry                *styles_ = nullptr;
    uint8_t                    style_count_ = 0;
    State                      state_ = State::Default;
    Display                   *display_ = nullptr; // Set only on the attached root.
    bool                       hidden_ = false;
    Group                     *group_ = nullptr;
    Object                    *group_previous_ = nullptr;
    Object                    *group_next_ = nullptr;
    bool                       clickable_ = true;
};

} // namespace lacon

#endif // LACON_CORE_OBJECT_HPP
