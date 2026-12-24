#pragma once
// Short forms for the tables of bindings.
#include "port/port.h"

namespace hgn::logic {
using port::addr;
using enum port::Convention;
template <auto Fn, port::Convention C = Thiscall> constexpr port::Binding at(addr where, const char* name) { return port::bind<Fn, C>("logix", where, name); }

// Member functions have the object as their first parameter.
template <auto Fn> struct Method;
template <class T, class R, class... A, R (T::*Fn)(A...)> struct Method<Fn> { static R call(T* self, A... a) { return (self->*Fn)(a...); } };
template <class T, class R, class... A, R (T::*Fn)(A...) const> struct Method<Fn> { static R call(const T* self, A... a) { return (self->*Fn)(a...); } };
template <auto Fn> constexpr port::Binding method(addr where, const char* name) { return at<&Method<Fn>::call>(where, name); }
} // namespace hgn::logic
