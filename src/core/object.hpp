#ifndef LACON_CORE_OBJECT_HPP
#define LACON_CORE_OBJECT_HPP

namespace lacon {

class Object {
  public:
    // Родитель владеет детьми. Дети создаются только отдельным new
    // (не на стеке, не как поля других объектов и не через new[]).
    // Рекомендуется new (std::nothrow) с проверкой результата.
    // Корень может иметь автоматическое время жизни. Конструктор не выделяет память.
    explicit Object(Object *parent = nullptr) noexcept;

    // Удаляет поддерево и исключает объект из списка родителя.
    // Деструкторы производных классов не должны менять другие узлы дерева.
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

  private:
    // Исключает из списка, сохраняя parent_ для последующей вставки.
    void unlink_from_siblings() noexcept;

    Object *parent_;
    Object *first_child_;
    Object *last_child_;
    Object *previous_sibling_;
    Object *next_sibling_;
};

} // namespace lacon

#endif // LACON_CORE_OBJECT_HPP
