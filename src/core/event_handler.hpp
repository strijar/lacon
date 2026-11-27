#ifndef LACON_CORE_EVENT_HANDLER_HPP
#define LACON_CORE_EVENT_HANDLER_HPP

// Optional C++ lambda helper. The non-template Event/Object API stays separate.

#include "event.hpp"

#include <type_traits>
#include <utility>

namespace lacon {

// Stores the callable by value, without allocation/type erasure. Captures follow
// ordinary C++ lifetime rules; reference captures must remain alive during calls.
// Like EventHandler, the adapter cannot move/copy and never auto-unsubscribes.

template <class Function>

class LambdaEventHandler final : public EventHandler {
    static_assert(std::is_nothrow_move_constructible<Function>::value, "Event callable must be nothrow move constructible");
    static_assert(std::is_nothrow_invocable_r<void, Function &, Event &>::value, "Event callable must accept Event& and be noexcept");

  public:
    explicit LambdaEventHandler(Function &&function) noexcept
        : function_(std::move(function)) {
    }

    void handle(Event &event) noexcept override {
        function_(event);
    }

  private:
    Function function_;
};

// Keep the result in a named variable and explicitly detach before destruction.
// C++17 guaranteed copy elision constructs the nonmovable adapter in place.
// Copying an lvalue callable or moving an rvalue must also be noexcept.

template <class Function>

auto make_event_handler(Function &&function) noexcept -> LambdaEventHandler<typename std::decay<Function>::type> {
    using Stored = typename std::decay<Function>::type;

    static_assert(std::is_nothrow_constructible<Stored, Function &&>::value, "Capturing the event callable must be noexcept");

    return LambdaEventHandler<Stored>(Stored(std::forward<Function>(function)));
}

} // namespace lacon
#endif // LACON_CORE_EVENT_HANDLER_HPP
