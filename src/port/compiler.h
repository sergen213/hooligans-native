#pragma once
#include "runtime/guest.h"

namespace hgn::port {
// The compiler counts down in 32 bits and tests the sign *after* decrementing.
// Update both fields before calling the destructor: a failed element is never retried.
template <class Destroy> struct ArrayDestruction {
    guest::addr cursor;
    uint32_t stride, remaining;
    Destroy destroy;

    void finish() {
        while (int32_t(--remaining) >= 0) {
            cursor -= stride;
            destroy(cursor);
        }
    }

    void from_first() {
        cursor += remaining * stride;
        struct Unwind {
            ArrayDestruction& array;
            ~Unwind() noexcept {
                // On normal exit the count has gone negative. A second failure during cleanup terminates.
                if (int32_t(array.remaining) >= 0) array.finish();
            }
        } unwind{*this};
        finish();
    }
};

struct ElementDestructor {
    guest::addr function;
    void operator()(guest::addr element) const { guest::thiscall(function, element); }
};
inline void destroy_array(guest::addr first, uint32_t stride, uint32_t count, guest::addr destructor) {
    ArrayDestruction{first, stride, count, ElementDestructor{destructor}}.from_first();
}
inline void destroy_remaining(guest::addr failed, uint32_t stride, uint32_t count, guest::addr destructor) {
    ArrayDestruction{failed, stride, count, ElementDestructor{destructor}}.finish();
}

struct ExceptionBase {
    guest::addr table;
    guest::Ptr<char> message;
    uint32_t owns_message;
};
static_assert(sizeof(ExceptionBase) == 12);

template <guest::addr Table> void destroy_exception(ExceptionBase* self) {
    self->table = Table;
    if (self->owns_message) guest::free(self->message.value);
}
} // namespace hgn::port
