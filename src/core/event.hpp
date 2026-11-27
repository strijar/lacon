#ifndef LACON_CORE_EVENT_HPP
#define LACON_CORE_EVENT_HPP

#include <stdint.h>

namespace lacon {

class Object;

enum class EventCode : uint32_t {
    User = 0x10000
};

// Синхронное событие одного объекта, живущее на стеке send_event().
// Все операции с объектами и событиями выполняются в одном потоке.
// Ссылку на Event нельзя сохранять после возврата из обработчика.

class Event {
  public:
    Event(const Event &) = delete;
    Event &operator=(const Event &) = delete;

    Event(Event &&) = delete;
    Event &operator=(Event &&) = delete;

    // После уничтожения цели возвращает nullptr.

    Object   *target() const noexcept;
    EventCode code() const noexcept;

    // Не владеет param: вызывающий код обеспечивает его время жизни
    // до возврата send_event(). nullptr допустим.

    void *param() const noexcept;

    // Прекращает последующие вызовы только этого события.
    // Уже исполняющийся обработчик должен сам выполнить return.

    void stop() noexcept;

    // true при stop() или уничтожении цели. Проверять после вложенного
    // события/базового on_event() до обращения к полям своего объекта.

    bool stopped() const noexcept;

  private:
    friend class Object;

    Event(Object *target, EventCode code, void *param) noexcept;
    ~Event() noexcept;

    static void   mark_deleted(Object *target) noexcept;
    static Event *active_head_;

    Object   *target_;
    EventCode code_;
    void     *param_;
    Event    *previous_;
    bool      stopped_;
    bool      deleted_;
};

// Object заимствует обработчик; состояние хранится в полях производного класса.
// До уничтожения нужно снять все регистрации в ещё живых Object и завершить
// все вызовы handle(), включая внешние вызовы при вложенной диспетчеризации.
// Уничтожать выполняющийся обработчик нельзя, даже после снятия регистрации.
// Деструктор не отписывается автоматически. Удаление Object не удаляет обработчик.

class EventHandler {
  public:
    EventHandler() noexcept = default;
    virtual ~EventHandler() noexcept = default;

    EventHandler(const EventHandler &) = delete;
    EventHandler &operator=(const EventHandler &) = delete;
    EventHandler(EventHandler &&) = delete;
    EventHandler &operator=(EventHandler &&) = delete;

    virtual void handle(Event &event) noexcept = 0;
};

} // namespace lacon

#endif // LACON_CORE_EVENT_HPP
