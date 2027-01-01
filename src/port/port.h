#pragma once
// Connects our C++ functions to the numbers by which the objects of the game know them.
//
// Tables of virtual functions, handlers of messages and saved classes name a function by its address in the program of 2002. Each part of
// the game lists its functions with these addresses in a table of Binding. install() puts them there.
#include "runtime/guest.h"
#include <new>
#include <span>

namespace hgn::port {
using guest::addr;
template <class T> using Ptr = guest::Ptr<T>;

enum class Convention : uint8_t { Cdecl, Stdcall, Thiscall };
// What the caller can see of the result.
enum class Result : uint8_t { None, Byte, Word, Dword, Qword, Float };
struct Binding {
    const char* module;                            // nullptr: `at` is an address of this process
    addr at;                                       // in the original file, as a disassembler shows it
    const char* name;
    guest::Handler run;
    Convention convention;
    Result result;
    uint8_t slots;                                 // 4-byte arguments on the stack
    bool library = false;                          // replaces part of the C library: always used and never compared
    addr unwind_entry = 0;                         // part of this function's frame, never a separate callable target
    bool native_callers_only = false;              // the original throws across this call; C++ returns an error instead

    constexpr Binding for_native_callers() const {
        Binding copy = *this;
        copy.native_callers_only = true;
        return copy;
    }

    constexpr Binding with_unwind(addr entry) const {
        Binding owner = *this;
        owner.unwind_entry = entry;
        return owner;
    }
};

namespace detail {
template <class R> constexpr Result result_of() {
    if constexpr (std::is_void_v<R>) return Result::None;
    else if constexpr (std::is_floating_point_v<R>) return Result::Float;
    else return sizeof(R) == 1 ? Result::Byte : sizeof(R) == 2 ? Result::Word : sizeof(R) == 8 && !std::is_pointer_v<R> ? Result::Qword : Result::Dword;
}
void return_float(double);                         // leaves the value where invoke() finds it
uint32_t stack_bytes(const Binding&);
template <auto Fn, Convention C> struct Glue;
template <class R, class... A, R (*Fn)(A...), Convention C> struct Glue<Fn, C> {
    static constexpr uint32_t words = (0 + ... + guest::detail::slots<A>);
    static constexpr uint8_t slots = uint8_t(words - (C == Convention::Thiscall ? 1 : 0));
    static void run(guest::Call& c) {
        uint32_t all[words + 1];
        uint32_t* p = all;
        if constexpr (C == Convention::Thiscall) *p++ = c.r.ecx;
        for (uint32_t i = 0; i < slots; ++i) *p++ = c.args[i];
        [[maybe_unused]] const uint32_t* a = all;
        struct Pack { std::tuple<A...> t; } pack{std::tuple<A...>{guest::detail::take<A>(a)...}};
        if constexpr (std::is_void_v<R>) std::apply(Fn, pack.t);
        else if constexpr (std::is_floating_point_v<R>) return_float(std::apply(Fn, pack.t));
        else guest::detail::give<R>(c.r, std::apply(Fn, pack.t));
    }
    static constexpr Result result = result_of<R>();
};
} // namespace detail

// The C++ function has the parameters of the original; the first one of a Thiscall is the object.
template <auto Fn, Convention C = Convention::Thiscall> constexpr Binding bind(const char* module, addr at, const char* name) {
    using G = detail::Glue<Fn, C>;
    return {module, at, name, &G::run, C, G::result, G::slots};
}

template <auto Fn, Convention C = Convention::Cdecl> constexpr Binding bind_library(const char* module, addr at, const char* name) {
    Binding b = bind<Fn, C>(module, at, name);
    b.library = true;
    return b;
}

// ---- calls by address -----------------------------------------------------------------------------------
struct Answer { uint32_t eax = 0, edx = 0; double st0 = 0; };
Answer invoke(addr function, uint32_t ecx, std::span<const uint32_t> args, bool is_float);
addr place(const char* module, addr at);           // where the function is in this process

namespace detail {
template <class T> void push(uint32_t*& p, T v) {
    if constexpr (std::is_pointer_v<T>) *p++ = guest::to_guest(v);
    else { uint32_t w[2] = {}; std::memcpy(w, &v, sizeof v); for (uint32_t i = 0; i < guest::detail::slots<T>; ++i) *p++ = w[i]; }
}
template <class R> R answer(const Answer& a) {
    if constexpr (std::is_void_v<R>) return;
    else if constexpr (std::is_floating_point_v<R>) return R(a.st0);
    else if constexpr (std::is_pointer_v<R>) return guest::ptr<std::remove_pointer_t<R>>(a.eax);
    else if constexpr (sizeof(R) == 8) return R(uint64_t(a.edx) << 32 | a.eax);
    else if constexpr (std::is_same_v<R, bool>) return uint8_t(a.eax) != 0; // the rest of eax is garbage
    else return R(a.eax);
}
} // namespace detail
template <class Signature> struct Original;
// Original<int(Thing*, int)>{"logix", 0x10001000}(thing, 3)
template <class R, class... A> struct Original<R(A...)> {
    const char* module;
    addr at;
    Convention convention = Convention::Thiscall;
    R operator()(A... args) const { return call(place(module, at), convention, args...); }
    static R call(addr function, Convention c, A... args) {
        uint32_t words[(1 + ... + guest::detail::slots<A>)];
        uint32_t* p = words;
        (detail::push(p, args), ...);
        const bool self = c == Convention::Thiscall;
        return detail::answer<R>(invoke(function, self ? words[0] : 0, {words + self, p}, std::is_floating_point_v<R>));
    }
};
// A local variable whose address fits into 32 bits, for functions that take or keep it. Zeroed.
addr push_stack(uint32_t bytes);
void pop_stack(uint32_t bytes);
template <class T> class Temporary {
    static_assert(alignof(T) <= 4);
    static constexpr uint32_t kBytes = (sizeof(T) + 15) & ~15u;
    T* object_ = ::new (guest::ptr(push_stack(kBytes))) T{};
public:
    Temporary() = default;
    ~Temporary() { pop_stack(kBytes); }
    Temporary(const Temporary&) = delete;
    Temporary& operator=(const Temporary&) = delete;
    T& operator*() const { return *object_; }
    T* operator->() const { return object_; }
};

// Virtual function in the given slot of the object's table.
template <class R, class... A> R virtual_call(void* object, uint32_t slot, A... args) {
    const addr table = *static_cast<const addr*>(object);
    return Original<R(void*, A...)>::call(guest::ref<addr>(table + slot * 4), Convention::Thiscall, object, args...);
}

// ---- installing ---------------------------------------------------------------------------------------
void install(std::span<const Binding>);           // after the modules have their places, before the game starts; may be called for each table
// Functions that other modules use by name, or Original by the old address, of a module that has no place of its own. "library" are those
// that change something outside the memory of the game. Before the other modules are built.
void provide(std::span<const Binding>);
bool is_provided(const char* module);
bool is_provided_name(const char*);               // of a function that is not "library"
void set_machine_float(void (*give)(double), double (*take)()); // for src/compare
} // namespace hgn::port
