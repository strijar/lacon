#include "core/object.hpp"
#include "core/event_handler.hpp"

#include <cstdio>
#include <new>

using lacon::Event;
using lacon::EventCode;
using lacon::EventHandler;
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
        if (event.stopped())
            return;

        // User payload remains separate from the handler's typed state.
        std::printf("virtual %s: param=%d\n", name_, *static_cast<int *>(event.param()));
    }

  private:
    const char *name_;
};

class Counter : public EventHandler {
  public:
    explicit Counter(const char *name) noexcept
        : name_(name) {
    }

    unsigned calls = 0;

    void handle(Event &event) noexcept override {
        ++calls;
        std::printf("%s: param=%d\n", name_, *static_cast<int *>(event.param()));
    }

  private:
    const char *name_;
};

class ChangeHandlers : public EventHandler {
  public:
    ChangeHandlers(EventHandler &removed, EventHandler &added) noexcept
        : removed_(removed), added_(added) {
    }

    bool ok = true;

    void handle(Event &event) noexcept override {
        Object *object = event.target();
        int     nested_param = 2;

        // Removing the registration does not destroy this handler. The fifth
        // registration grows the array while the outer traversal remains active.
        ok = object->remove_event_handler(EventCode::User, *this) &&
             object->remove_event_handler(EventCode::User, removed_) &&
             object->add_event_handler(EventCode::User, added_);
        if (!ok) {
            event.stop();
            return;
        }

        std::puts("nested event sees added handler and skips removed registrations");

        const bool alive = object->send_event(EventCode::User, &nested_param);

        ok = ok && alive;
        if (event.stopped())
            return;
        std::puts("back in outer event");
    }

  private:
    EventHandler &removed_;
    EventHandler &added_;
};

class DeleteFromNested : public EventHandler {
  public:
    explicit DeleteFromNested(EventHandler &added) noexcept
        : added_(added) {
    }

    Object *parent = nullptr;
    bool    ok = true;

    void handle(Event &event) noexcept override {
        if (*static_cast<int *>(event.param()) == 0) {
            int        nested_param = 1;
            const bool alive = event.target()->send_event(EventCode::User, &nested_param);

            // This handler is external to the deleted tree and remains alive
            // until both handle() calls return. Do not access the deleted target.
            ok = ok && !alive && event.stopped() && event.target() == nullptr;
            std::puts("nested event returned: outer target is also gone");
            return;
        }

        ok = event.target()->add_event_handler(EventCode::User, added_) &&
             event.target()->remove_event_handler(EventCode::User, *this);

        Object *doomed = parent;

        parent = nullptr;
        std::puts("delete parent from nested handler");
        delete doomed;
        return;
    }

  private:
    EventHandler &added_;
};

int main() {
    // External handlers are declared first, so targets are destroyed first even
    // on an early return. No callbacks/context or multiple inheritance needed.
    Counter        unexpected("ERROR: removed/skipped handler");
    Counter        added("added handler");
    Counter        tail("tail handler");
    auto           stop = lacon::make_event_handler([](Event &event) noexcept {
        if (*static_cast<int *>(event.param()) == 1) {
            std::puts("stop outer event (object stays alive)");
            event.stop();
        }
    });
    ChangeHandlers change(unexpected, added);
    DemoObject     object("stable");
    int            param = 1;

    if (!object.add_event_handler(EventCode::User, change) ||
        !object.add_event_handler(EventCode::User, unexpected) ||
        !object.add_event_handler(EventCode::User, stop) ||
        !object.add_event_handler(EventCode::User, tail) ||
        object.add_event_handler(EventCode::User, tail))
        return 1;

    if (!object.send_event(EventCode::User, &param) || !change.ok ||
        added.calls != 1 || tail.calls != 1 || unexpected.calls != 0)
        return 1;

    param = 3;
    if (!object.send_event(EventCode::User, &param) || added.calls != 2 || tail.calls != 2 ||
        !object.remove_event_handler(EventCode::User, added) ||
        object.remove_event_handler(EventCode::User, added))
        return 1;

    // A short-lived listener is explicitly detached while the target stays alive.
    {
        unsigned calls = 0;
        auto     temporary = lacon::make_event_handler([&calls, count = 0u](Event &event) mutable noexcept {
            calls = ++count;
            std::printf("lambda handler: param=%d, calls=%u\n", *static_cast<int *>(event.param()), calls);
        });

        if (!object.add_event_handler(EventCode::User, temporary))
            return 1;

        const bool alive = object.send_event(EventCode::User, &param) && object.send_event(EventCode::User, &param);
        const bool detached = object.remove_event_handler(EventCode::User, temporary);

        if (!alive || !detached || calls != 2)
            return 1;
    }

    if (!object.send_event(EventCode::User, &param) || tail.calls != 5)
        return 1;

    Counter          deleted_added("ERROR: added during deletion");
    Counter          deleted_skipped("ERROR: after target deletion");
    DeleteFromNested deleting(deleted_added);
    Object           root;
    Object          *parent = new (std::nothrow) DemoObject("parent", &root);

    if (!parent)
        return 1;

    Object *child = new (std::nothrow) DemoObject("child", parent);

    if (!child)
        return 1;

    deleting.parent = parent;
    if (!child->add_event_handler(EventCode::User, deleting))
        return 1;

    // Same handler may be registered for different codes. Fill the initial array
    // so addition inside nested handle() also exercises array relocation.
    for (uint32_t i = 0; i < 3; ++i) {
        if (!child->add_event_handler(static_cast<EventCode>(0x10000 + i), deleted_skipped))
            return 1;
    }

    param = 0;
    if (child->send_event(EventCode::User, &param) || !deleting.ok || root.first_child() ||
        deleted_added.calls != 0 || deleted_skipped.calls != 0)
        return 1;

    std::puts("events example: OK");
    return 0;
}
