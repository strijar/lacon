/*
 * Adapted from LVGL e69930b22c79def511f5985b3028d56d0b7dcf79:
 * src/misc/lv_event.c, src/misc/lv_event_private.h, src/core/lv_obj_event.c
 * and src/core/lv_obj.c (pointer event state transitions).
 * Preserves the active event chain, deletion marks, traversal bounds and
 * deferred handler cleanup. Uses native C++ dispatch and stable list storage.
 *
 * MIT licence
 * Copyright (c) 2025 LVGL Kft
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the “Software”), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "object.hpp"

#include <cstddef>
#include <new>

namespace lacon {

Event *Event::active_head_ = nullptr;

Event::Event(Object *target, EventCode code, void *param) noexcept
    : target_(target), code_(code), param_(param), previous_(active_head_),
      stopped_(false), deleted_(false) {
    active_head_ = this;
}

Event::~Event() noexcept {
    active_head_ = previous_;
}

Object *Event::target() const noexcept {
    return target_;
}

EventCode Event::code() const noexcept {
    return code_;
}

void *Event::param() const noexcept {
    return param_;
}

void Event::stop() noexcept {
    stopped_ = true;
}

bool Event::stopped() const noexcept {
    return stopped_ || deleted_;
}

void Event::mark_deleted(Object *target) noexcept {
    for (Event *event = active_head_; event; event = event->previous_) {
        if (event->target_ == target) {
            event->deleted_ = true;
            event->target_ = nullptr;
        }
    }
}

// Только хранилище обработчиков, не универсальный контейнер.

struct Object::EventList {
    struct Handler {
        EventCode     code;
        EventCallback callback;
        void         *context;
        bool          removed;
    };

    Handler   **items = nullptr;
    std::size_t size = 0;
    std::size_t capacity = 0;
    bool        traversing = false;
    bool        needs_cleanup = false;

    ~EventList() noexcept {
        for (std::size_t i = 0; i < size; ++i) {
            delete items[i];
        }

        delete[] items;
    }

    Handler *find(EventCode code, EventCallback callback, void *context) noexcept {
        for (std::size_t i = 0; i < size; ++i) {
            Handler *handler = items[i];

            if (!handler->removed && handler->code == code &&
                handler->callback == callback && handler->context == context) {
                return handler;
            }
        }

        return nullptr;
    }

    bool add(EventCode code, EventCallback callback, void *context) noexcept {
        if (find(code, callback, context)) {
            return false;
        }

        Handler *handler = new (std::nothrow) Handler { code, callback, context, false };

        if (!handler) {
            return false;
        }

        if (size == capacity) {
            // Ограничить и арифметику размера, и длину массива для new[].

            constexpr std::size_t max_capacity = PTRDIFF_MAX / sizeof(Handler *);

            if (capacity > max_capacity - 4) {
                delete handler;
                return false;
            }

            const std::size_t new_capacity = capacity + 4;
            Handler         **new_items = new (std::nothrow) Handler *[new_capacity];

            if (!new_items) {
                delete handler;
                return false;
            }

            for (std::size_t i = 0; i < size; ++i) {
                new_items[i] = items[i];
            }

            delete[] items;
            items = new_items;
            capacity = new_capacity;
        }

        items[size++] = handler;
        return true;
    }

    void cleanup() noexcept {
        if (traversing || !needs_cleanup) {
            return;
        }

        std::size_t kept = 0;

        for (std::size_t i = 0; i < size; ++i) {
            if (items[i]->removed) {
                delete items[i];
            } else {
                items[kept++] = items[i];
            }
        }

        size = kept;
        needs_cleanup = false;
        if (size == 0) {
            delete[] items;
            items = nullptr;
            capacity = 0;
        }
    }
};

bool Object::add_event_handler(EventCode code, EventCallback callback, void *context) noexcept {
    if (!callback) {
        return false;
    }

    EventList *list = event_list_;

    if (!list) {
        list = new (std::nothrow) EventList;
        if (!list) {
            return false;
        }
    }

    if (!list->add(code, callback, context)) {
        if (!event_list_) {
            delete list;
        }
        return false;
    }

    event_list_ = list;
    return true;
}

bool Object::remove_event_handler(EventCode code, EventCallback callback, void *context) noexcept {
    if (!event_list_) {
        return false;
    }

    EventList::Handler *handler = event_list_->find(code, callback, context);

    if (!handler) {
        return false;
    }

    handler->removed = true;
    event_list_->needs_cleanup = true;
    event_list_->cleanup();

    return true;
}

void Object::release_event_handlers() noexcept {
    // Если список активен, внешний проход увидит deleted_ в своём Event
    // и освободит список. Вложенные проходы не владеют этим освобождением.

    if (event_list_ && !event_list_->traversing) {
        delete event_list_;
    }

    event_list_ = nullptr;
}

bool Object::send_event(EventCode code, void *param) noexcept {
    Event event(this, code, param);

    on_event(event);
    if (event.stopped()) {
        return !event.deleted_;
    }

    // Получать список только после on_event(): тот мог создать его или удалить this.

    EventList *list = event_list_;

    if (!list) {
        return true;
    }

    const bool        was_traversing = list->traversing;
    const std::size_t size = list->size;

    list->traversing = true;

    for (std::size_t i = 0; i < size && !event.stopped(); ++i) {
        // Не сохранять адрес буфера массива: callback может расширить его.

        EventList::Handler *handler = list->items[i];

        if (handler->removed || handler->code != code) {
            continue;
        }

        handler->callback(event, handler->context);
    }

    // После пользовательских вызовов this может уже не существовать.
    // Дальше используются только стековый Event и независимое состояние списка.

    if (!was_traversing) {
        if (event.deleted_) {
            delete list;
        } else {
            list->traversing = false;
            list->cleanup();
        }
    }

    return !event.deleted_;
}

// State transitions from LVGL src/core/lv_obj.c: precede application callbacks.
void Object::on_event(Event &event) noexcept {
    if (event.code() == EventCode::Pressed && (state() & State::Disabled) == State::Default) {
        set_state(state() | State::Pressed);
    } else if (event.code() == EventCode::ScrollBegin) {
        set_state(state() | State::Scrolled);
    } else if (event.code() == EventCode::ScrollEnd) {
        set_state(State(uint16_t(state()) & ~uint16_t(State::Scrolled)));
    } else if (event.code() == EventCode::Released || event.code() == EventCode::PressLost) {
        set_state(State(uint16_t(state()) & ~uint16_t(State::Pressed)));
    }
}

} // namespace lacon
