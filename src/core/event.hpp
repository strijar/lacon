#ifndef LACON_CORE_EVENT_HPP
#define LACON_CORE_EVENT_HPP

#include <stdint.h>

namespace lacon {

class Object;

enum class Key : uint32_t {
    Up = 17,
    Down = 18,
    Right = 19,
    Left = 20,
    Escape = 27,
    Delete = 127,
    Backspace = 8,
    Enter = 10,
    Next = 9,
    Previous = 11,
    Home = 2,
    End = 3
};

enum class EventCode : uint32_t {
    Pressed = 1,
    Pressing = 2,
    PressLost = 3,
    Clicked = 10, // LVGL LV_EVENT_CLICKED: release without scrolling.
    Released = 11,
    ScrollBegin = 12,
    ScrollEnd = 14,
    Scroll = 15,
    Key = 17,
    Focused = 19,
    Defocused = 20,
    Ready = 38, // Single-line Textarea confirmed with Enter; null param.
    Cancel = 39,
    ValueChanged = 35, // Widget changed through input; param is nullptr.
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

    void    *param() const noexcept;

    uint32_t key() const noexcept {
        return code_ == EventCode::Key && param_ ? *static_cast<const uint32_t *>(param_) : 0;
    }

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

// Callback не должен выбрасывать исключения.
// context заимствован у приложения; nullptr допустим. Снятие регистрации
// не завершает активный вызов. После уничтожения context обращаться к нему
// нельзя, в том числе после возврата из вложенного события.

using EventCallback = void (*)(Event &event, void *context);

} // namespace lacon

#endif // LACON_CORE_EVENT_HPP
