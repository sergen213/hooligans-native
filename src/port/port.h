#pragma once
// Bridge for the rewrite: connects C++ functions to the places of the original functions they replace.
//
// It exists only while original code is left. A module of the rewrite lists its functions in a table of Binding; install() makes
// the running game call them. In check mode both versions run from the same state and everything they changed is compared.
//
//   HGN_PORT=native|check|original   native (default) uses the C++ functions, original leaves the game alone
//   HGN_PORT_ONLY=name,name          only these functions, and all library functions
//   HGN_PORT_SAMPLES=64              comparisons for each doubling of the calls of a function; 4 is quick, 64 is for results that count
//   HGN_PORT_REPORT=FILE             one line per function at the end: calls, compared, skipped, different
#include "runtime/guest.h"
#include <new>
#include <span>

namespace hgn::port {
using guest::addr;
template <class T> using Ptr = guest::Ptr<T>;

enum class Convention : uint8_t { Cdecl, Stdcall, Thiscall };
// What the caller of the original can see of the result. The upper part of eax is garbage after a function that returns bool.
enum class Result : uint8_t { None, Byte, Word, Dword, Qword, Float };
struct Binding {
    const char* module;                            // nullptr: `at` is an address of this process
    addr at;                                       // at the module's preferred base, as a disassembler shows it
    const char* name;
    guest::Handler run;
    Convention convention;
    Result result;
    uint8_t slots;                                 // 4-byte arguments on the stack
    bool library = false;                          // replaces part of the C library: always used and never compared
};

namespace detail {
template <class R> constexpr Result result_of() {
    if constexpr (std::is_void_v<R>) return Result::None;
    else if constexpr (std::is_floating_point_v<R>) return Result::Float;
    else return sizeof(R) == 1 ? Result::Byte : sizeof(R) == 2 ? Result::Word : sizeof(R) == 8 && !std::is_pointer_v<R> ? Result::Qword : Result::Dword;
}
void return_float(double);                         // leaves the value where a 32-bit caller expects it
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

// ---- calls of functions that are still original code ----------------------------------------------------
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
// An object on the guest's stack, for original functions that take the address of a local variable of their caller. Zeroed.
addr push_stack(uint32_t bytes);                   // returns the new end of the stack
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
enum class Mode : uint8_t { Native, Check, Original };
Mode mode_from_environment();
void install(std::span<const Binding>, Mode);      // after the modules are mapped, before the game starts; may be called for each table
// Instead of a module that is not loaded any more: the other modules import these functions by name, and Original finds them by the old
// address. "library" are those that change something outside the memory of the game: a comparison ends there. Before the other modules are loaded.
void provide(std::span<const Binding>);
struct Total { uint32_t functions = 0, library = 0, compared = 0, different = 0, never_compared = 0, never_called = 0, undeclared = 0; }; // functions: without library
Total report();                                    // logs the summary of check mode and writes HGN_PORT_REPORT
} // namespace hgn::port
