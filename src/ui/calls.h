#pragma once
// What all interface classes share: virtual calls, making objects with the virtual tables of the original program, and the functions of
// XIIIGame.dll that only they use.
#include "base/control.h"
#include "base/engine.h"
#include "base/media.h"
#include "base/page.h"
#include "ui/platform.h"

namespace hgn::ui {
using namespace hgn::base;
using port::Ptr;
using platform::Color;
using Input = XIIIEngine::Input;

// Virtual function in the given slot.
template <class R = void, class... A> R call(void* object, uint32_t slot, A... arguments) { return port::virtual_call<R>(object, slot, arguments...); }

struct Point { int32_t x, y; };
Point cursor_position();                          // on the screen
XIIIFontNode* label_font();                       // the system font, or else the usual one

// Lets a member refer to another object, or to none, and tells both about it.
template <class T> T* change_reference(XIIIObject* owner, Ptr<T>& member, XIIIObject* value) {
    owner->end_reference_to(member.get());
    member.value = guest::to_guest(value);
    owner->refer_to(value);
    return member.get();
}
// For do_abort_reference_to(): forgets the object; true when the member was it.
template <class T> bool forget(Ptr<T>& member, const XIIIObject* object) {
    if (guest::to_guest(object) != member.value) return false;
    member.value = 0;
    return true;
}
template <class T> void destroy(Ptr<T>& member) {
    destroy_object(member.get());
    member.value = 0;
}

template <class T> void use_table(T* object, addr table) { object->table = port::place("hooligans", table); }
template <class T, T* (*Construct)(T*), class Whole = T> T* create() { // null when memory is missing. Whole: a class with more members
    const auto object = guest::ptr<T>(allocate(sizeof(Whole)));
    return object ? Construct(object) : nullptr;
}
// The sine and the cosine of the processor, times a factor, rounded once, as the original has them.
long double sine(double angle);
long double cosine(double angle);
double times(long double exact, double factor);

// What a list is told after it was built up.
void populate(XIIIList* list);
void activate(XIIIList* list);
} // namespace hgn::ui
