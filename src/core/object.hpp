#ifndef LACON_CORE_OBJECT_HPP
#define LACON_CORE_OBJECT_HPP

#include "event.hpp"
#include "area.hpp"

namespace lacon {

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

    // Pixel geometry, applied immediately, without styles/layout or notifications.
    // New objects have size 0x0 and relative position (0, 0).
    // False leaves the whole tree unchanged: invalid size/position or any
    // descendant would exceed coord_min..coord_max. Zero sizes are allowed.
    bool set_position(int32_t x, int32_t y) noexcept;
    bool set_absolute_position(int32_t x, int32_t y) noexcept;
    bool set_size(int32_t width, int32_t height) noexcept;

    Point   position() const noexcept; // Relative to parent's top-left; absolute for root.
    Point   absolute_position() const noexcept;
    Size    size() const noexcept;
    int32_t width() const noexcept;
    int32_t height() const noexcept;
    Area    area() const noexcept; // Absolute inclusive bounds, returned by value.

    // Translation only, no clipping. Input points are in the plain pixel range.
    Point local_to_absolute(Point point) const noexcept;
    Point absolute_to_local(Point point) const noexcept;

    // Тройка (code, callback, context) уникальна. Добавление выделяет память;
    // false при отказе памяти, nullptr callback или дубликате, без изменения списка.
    // Добавление из callback видно следующему/вложенному проходу;
    // добавление из on_event() видно последующему проходу этого события.
    bool add_event_handler(EventCode code, EventCallback callback, void *context = nullptr) noexcept;

    // false, если регистрации нет. Удаление (включая самоудаление) сразу
    // исключает запись из будущих вызовов; активный callback продолжает работу.
    bool remove_event_handler(EventCode code, EventCallback callback, void *context = nullptr) noexcept;

    // on_event(), затем callbacks в порядке регистрации. Сам обход не аллоцирует.
    // true: цель жива, даже если вызван stop(); false: цель уничтожена.
    // delete из обработчика допустим только для динамического объекта.
    // После удаления this/предка немедленно вернуться, не обращаясь к объекту;
    // локальные RAII-деструкторы тоже не должны обращаться к нему.
    // После потенциально удаляющего вызова проверять свой Event::stopped().
    // Это не гарантирует жизнь других объектов или сохранённых указателей.
    bool send_event(EventCode code, void *param = nullptr) noexcept;

  protected:
    // Производный класс явно вызывает базовый метод, если это необходимо.
    virtual void on_event(Event &event) noexcept;

  private:
    struct EventList;

    void release_event_handlers() noexcept;

    // Исключает из списка, сохраняя parent_ для последующей вставки.
    void unlink_from_siblings() noexcept;

    bool can_move_by(int32_t dx, int32_t dy) const noexcept;
    void move_by(int32_t dx, int32_t dy) noexcept;

    Object    *parent_;
    Object    *first_child_;
    Object    *last_child_;
    Object    *previous_sibling_;
    Object    *next_sibling_;
    EventList *event_list_;
    Area       coords_;
};

} // namespace lacon

#endif // LACON_CORE_OBJECT_HPP
