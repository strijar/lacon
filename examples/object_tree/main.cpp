#include "core/object.hpp"

#include <cstdio>
#include <new>

class NamedObject : public lacon::Object {
  public:
    explicit NamedObject(const char *name, lacon::Object *parent = nullptr) noexcept
        : Object(parent), name_(name) {
    }

    ~NamedObject() noexcept override {
        std::printf("destroy %s\n", name_);
    }

    const char *name() const noexcept {
        return name_;
    }

  private:
    const char *name_; // Строковый литерал живёт дольше объекта.
};

// В этом примере все узлы — NamedObject.
static void print_children(const lacon::Object &parent) {
    std::printf("forward:");

    for (const lacon::Object *child = parent.first_child(); child; child = child->next_sibling()) {
        std::printf(" %s", static_cast<const NamedObject *>(child)->name());
    }

    std::printf("\nreverse:");

    for (const lacon::Object *child = parent.last_child(); child; child = child->previous_sibling()) {
        std::printf(" %s", static_cast<const NamedObject *>(child)->name());
    }

    std::printf("\n");
}

int main() {
    NamedObject    root("root");
    lacon::Object *a = new (std::nothrow) NamedObject("a", &root);
    lacon::Object *b = new (std::nothrow) NamedObject("b", &root);
    lacon::Object *c = new (std::nothrow) NamedObject("c", &root);

    if (!a || !b || !c) {
        std::fprintf(stderr, "allocation failed\n");
        return 1; // root удалит уже созданных детей.
    }

    lacon::Object *leaf = new (std::nothrow) NamedObject("a.1", a);

    if (!leaf) {
        std::fprintf(stderr, "allocation failed\n");
        return 1;
    }

    std::puts("initial: a b c");
    print_children(root);

    if (!c->move_before(a) || !a->move_before(nullptr) || !b->move_before(b)) {
        return 1;
    }

    // Ошибки не должны менять дерево: другой родитель и отсутствие родителя.
    if (b->move_before(leaf) || root.move_before(nullptr)) {
        return 1;
    }

    std::puts("reordered: c b a");
    print_children(root);

    std::puts("delete subtree a (including a.1)");
    delete a;
    print_children(root);

    std::puts("leaving scope: root destroys remaining children");
    return 0;
}
