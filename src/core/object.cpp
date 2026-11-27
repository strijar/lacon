#include "object.hpp"

namespace lacon {

Object::Object(Object *parent) noexcept
    : parent_(parent), first_child_(nullptr), last_child_(nullptr),
      previous_sibling_(nullptr), next_sibling_(nullptr), event_list_(nullptr) {
    if (!parent_) {
        return;
    }

    previous_sibling_ = parent_->last_child_;
    if (previous_sibling_) {
        previous_sibling_->next_sibling_ = this;
    } else {
        parent_->first_child_ = this;
    }
    parent_->last_child_ = this;
}

Object::~Object() noexcept {
    Event::mark_deleted(this);
    release_event_handlers();

    if (parent_) {
        unlink_from_siblings();
        parent_ = nullptr;
    }

    while (first_child_) {
        delete first_child_;
    }
}

Object *Object::parent() noexcept {
    return parent_;
}

const Object *Object::parent() const noexcept {
    return parent_;
}

Object *Object::first_child() noexcept {
    return first_child_;
}

const Object *Object::first_child() const noexcept {
    return first_child_;
}

Object *Object::last_child() noexcept {
    return last_child_;
}

const Object *Object::last_child() const noexcept {
    return last_child_;
}

Object *Object::next_sibling() noexcept {
    return next_sibling_;
}

const Object *Object::next_sibling() const noexcept {
    return next_sibling_;
}

Object *Object::previous_sibling() noexcept {
    return previous_sibling_;
}

const Object *Object::previous_sibling() const noexcept {
    return previous_sibling_;
}

void Object::unlink_from_siblings() noexcept {
    if (previous_sibling_) {
        previous_sibling_->next_sibling_ = next_sibling_;
    } else {
        parent_->first_child_ = next_sibling_;
    }

    if (next_sibling_) {
        next_sibling_->previous_sibling_ = previous_sibling_;
    } else {
        parent_->last_child_ = previous_sibling_;
    }

    previous_sibling_ = nullptr;
    next_sibling_ = nullptr;
}

bool Object::move_before(Object *sibling) noexcept {
    if (!parent_) {
        return false;
    }

    if (sibling && sibling->parent_ != parent_) {
        return false;
    }

    if (sibling == this || sibling == next_sibling_) {
        return true;
    }

    unlink_from_siblings();

    next_sibling_ = sibling;
    previous_sibling_ = sibling ? sibling->previous_sibling_ : parent_->last_child_;
    if (previous_sibling_) {
        previous_sibling_->next_sibling_ = this;
    } else {
        parent_->first_child_ = this;
    }

    if (next_sibling_) {
        next_sibling_->previous_sibling_ = this;
    } else {
        parent_->last_child_ = this;
    }

    return true;
}

} // namespace lacon
