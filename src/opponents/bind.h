#pragma once
// Short forms for the tables of bindings of this module.
#include "opponents/tools.h"

namespace hgn::opponents {
using port::addr;
using port::Binding;
using port::Convention;
template <auto Member> struct Method;
template <class T, class R, class... A, R (T::*Member)(A...)> struct Method<Member> {
    static R call(T* self, A... a) { return (self->*Member)(a...); }
    static T* construct(T* self, A... a) { (self->*Member)(a...); return self; }
};
template <class T, class R, class... A, R (T::*Member)(A...) const> struct Method<Member> {
    static R call(const T* self, A... a) { return (self->*Member)(a...); }
};
template <auto Value> decltype(Value) answer() { return Value; }
template <class T> T* create_of_class() { return create<T>(); } // the classes of the original: objects whose values a stream sets

template <auto Fn, Convention C> constexpr Binding at(addr where, const char* name) { return port::bind<Fn, C>("hooligans", where, name); }
template <auto Member> constexpr Binding method(addr where, const char* name) { return at<&Method<Member>::call, Convention::Thiscall>(where, name); }
template <auto Member> constexpr Binding constructor(addr where, const char* name) { return at<&Method<Member>::construct, Convention::Thiscall>(where, name); }
template <auto Fn> constexpr Binding function(addr where, const char* name) { return at<Fn, Convention::Thiscall>(where, name); }
template <auto Fn> constexpr Binding tool(addr where, const char* name) { return at<Fn, Convention::Stdcall>(where, name); } // a method that does not need its object
template <auto Fn> constexpr Binding plain(addr where, const char* name) { return at<Fn, Convention::Cdecl>(where, name); }
template <class T> constexpr Binding factory(addr where, const char* name) { return plain<&create_of_class<T>>(where, name); }
template <auto Value> constexpr Binding constant(addr where, const char* name) { return plain<&answer<Value>>(where, name); }

std::span<const Binding> map_bindings();
std::span<const Binding> mind_bindings();
std::span<const Binding> task_bindings();
std::span<const Binding> task_class_bindings();
std::span<const Binding> proposition_bindings();
std::span<const Binding> objective_bindings();
} // namespace hgn::opponents
