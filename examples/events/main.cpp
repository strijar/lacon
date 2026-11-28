#include "core/object.hpp"

#include <cstdio>
#include <new>

using lacon::Event;
using lacon::EventCode;
using lacon::Object;

class DemoObject : public Object {
  public:
    explicit DemoObject(const char *name, Object *parent = nullptr) noexcept
        : Object(parent), name_(name) {
    }

    ~DemoObject() noexcept override {
        std::printf("destroy %s\n", name_);
    }

  protected:
    void on_event(Event &event) noexcept override {
        Object::on_event(event);
        if (event.stopped()) {
            return;
        }

        std::printf("virtual %s: param=%d\n", name_, *static_cast<int *>(event.param()));
    }

  private:
    const char *name_; // Строковый литерал.
};

struct Context {
    bool    ok = true;
    int     tail_calls = 0;
    int     added_calls = 0;
    Object *parent = nullptr;
};

static void unexpected(Event &, void *context) {
    static_cast<Context *>(context)->ok = false;
    std::puts("ERROR: removed/skipped callback was called");
}

static void added(Event &event, void *context) {
    ++static_cast<Context *>(context)->added_calls;
    std::printf("added callback: param=%d\n", *static_cast<int *>(event.param()));
}

static void tail(Event &, void *context) {
    ++static_cast<Context *>(context)->tail_calls;
    std::puts("tail callback");
}

static void stop_outer(Event &event, void *) {
    if (*static_cast<int *>(event.param()) == 1) {
        std::puts("stop outer event (object stays alive)");
        event.stop();
    }
}

static void change_handlers(Event &event, void *context) {
    Context &state = *static_cast<Context *>(context);
    Object  *object = event.target();
    int      nested_param = 2;

    // Записи пока только помечаются. Добавление пятой записи расширяет массив.
    state.ok = object->remove_event_handler(EventCode::User, change_handlers, context) &&
               object->remove_event_handler(EventCode::User, unexpected, context) &&
               object->add_event_handler(EventCode::User, added, context);
    if (!state.ok) {
        event.stop();
        return;
    }

    std::puts("nested event sees added handler and skips removed handlers");

    bool alive = object->send_event(EventCode::User, &nested_param);

    state.ok = state.ok && alive;
    if (event.stopped()) {
        return;
    }

    std::puts("back in outer event");
}

static void delete_from_nested(Event &event, void *context) {
    Context &state = *static_cast<Context *>(context);

    if (*static_cast<int *>(event.param()) == 0) {
        int  nested_param = 1;
        bool alive = event.target()->send_event(EventCode::User, &nested_param);

        // state и Event находятся вне удалённого дерева. К объекту не обращаемся.
        state.ok = state.ok && !alive && event.stopped() && event.target() == nullptr;
        std::puts("nested event returned: outer target is also gone");
        return;
    }

    // Расширение массива и самоудаление регистрации при двух активных обходах.
    state.ok = event.target()->add_event_handler(EventCode::User, added, context) &&
               event.target()->remove_event_handler(EventCode::User, delete_from_nested, context);

    Object *parent = state.parent;

    state.parent = nullptr;
    std::puts("delete parent from nested callback");
    delete parent;
    return;
}

// Only existing Object children; these are not placeholder widgets.
class Window : public Object {
  public:
    explicit Window(Object *parent = nullptr) noexcept
        : Object(parent) {
        ok_ = new (std::nothrow) Object(this);
        cancel_ = new (std::nothrow) Object(this);
        changed_ = new (std::nothrow) Object(this);
        ready_ = ok_ && cancel_ && changed_ &&
                 ok_->add_event_handler<&Window::on_ok>(EventCode::User, this) &&
                 cancel_->add_event_handler<&Window::on_cancel>(EventCode::User, this) &&
                 changed_->add_event_handler<&Window::on_changed>(EventCode::User, this);
    }

    bool demonstrate() noexcept {
        if (!ready_)
            return false;

        Object *button = ok_; // Plain Object; the example sends the click explicitly.

        if (!button->add_event_handler<&Window::on_click>(EventCode::Clicked, this))
            return false;

        if (!button->send_event(EventCode::Clicked) || click_calls_ != 1)
            return false;

        if (!button->remove_event_handler<&Window::on_click>(EventCode::Clicked, this))
            return false;

        if (!button->send_event(EventCode::Clicked) || click_calls_ != 1)
            return false;

        if (ok_->add_event_handler<&Window::on_ok>(EventCode::User, this))
            return false;

        if (!ok_->send_event(EventCode::User) || !cancel_->send_event(EventCode::User) ||
            !changed_->send_event(EventCode::User))
            return false;

        if (!changed_->remove_event_handler<&Window::on_changed>(EventCode::User, this) ||
            changed_->remove_event_handler<&Window::on_changed>(EventCode::User, this) ||
            !changed_->send_event(EventCode::User) || changed_calls_ != 1)
            return false;

        if (!changed_->add_event_handler<&Window::on_changed>(EventCode::User, this) ||
            !changed_->send_event(EventCode::User))
            return false;

        return ok_calls_ == 1 && cancel_calls_ == 1 && changed_calls_ == 2;
    }

    // No explicit unsubscribe: this window owns all sources; destructors do not dispatch.
  private:
    void on_click(Event &) {
        ++click_calls_;
        std::puts("Window::on_click");
    }

    void on_ok(Event &) {
        ++ok_calls_;
    }

    void on_cancel(Event &event) {
        ++cancel_calls_;
        event.stop();
    }

    void on_changed(Event &) {
        ++changed_calls_;
    }

    Object  *ok_ = nullptr;
    Object  *cancel_ = nullptr;
    Object  *changed_ = nullptr;
    bool     ready_ = false;
    unsigned click_calls_ = 0;
    unsigned ok_calls_ = 0;
    unsigned cancel_calls_ = 0;
    unsigned changed_calls_ = 0;
};

int main() {
    Window window;

    if (!window.demonstrate())
        return 1;

    Context    state;
    DemoObject object("stable");
    int        param = 1;

    if (!object.add_event_handler(EventCode::User, change_handlers, &state) ||
        !object.add_event_handler(EventCode::User, unexpected, &state) ||
        !object.add_event_handler(EventCode::User, stop_outer, &state) ||
        !object.add_event_handler(EventCode::User, tail, &state)) {
        return 1;
    }

    if (!object.send_event(EventCode::User, &param) || !state.ok ||
        state.added_calls != 1 || state.tail_calls != 1) {
        return 1;
    }

    param = 3;
    if (!object.send_event(EventCode::User, &param) || !state.ok ||
        state.added_calls != 2 || state.tail_calls != 2 ||
        !object.remove_event_handler(EventCode::User, added, &state)) {
        return 1;
    }

    Context deleting;
    Object  root; // Освобождает дерево также при ошибке выделения памяти.
    Object *parent = new (std::nothrow) DemoObject("parent", &root);

    if (!parent) {
        return 1;
    }

    Object *child = new (std::nothrow) DemoObject("child", parent);

    if (!child) {
        return 1;
    }

    deleting.parent = parent;
    if (!child->add_event_handler(EventCode::User, delete_from_nested, &deleting)) {
        return 1;
    }

    // Заполнить начальный массив; первый из этих обработчиков подходит по коду,
    // но не должен вызываться после удаления цели.
    for (uint32_t i = 0; i < 3; ++i) {
        if (!child->add_event_handler(static_cast<EventCode>(0x10000 + i), unexpected, &deleting)) {
            return 1;
        }
    }

    param = 0;
    if (child->send_event(EventCode::User, &param) || !deleting.ok || root.first_child()) {
        return 1;
    }

    std::puts("events example: OK");
    return 0;
}
