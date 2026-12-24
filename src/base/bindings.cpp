// Where the functions of this module sit in the original files. The compiler put a copy of the library into each of them.
#include "base/bindings.h"
#include "base/array.h"
#include "base/memory.h"

namespace hgn::base {
namespace {
using enum port::Convention;
// The original passes the addresses of three members beside the object.
bool resize(Array* a, void*, void*, void*, int32_t wanted, int32_t, int32_t size) { return a->resize(wanted, size); }
bool reserve(Array* a, void*, void*, void*, int32_t wanted, int32_t, int32_t size) { return a->reserve(wanted, size); }
bool remove(Array* a, void*, void*, void*, int32_t first, int32_t n, int32_t, int32_t size) { return a->remove(first, n, size); }
bool grow_pointers(Array* a, int32_t by) { return a->resize(a->count + by, 4); }
bool reserve_pointers(Array* a, int32_t wanted) { return a->reserve(wanted, 4); }
addr reallocate_block(addr* block, uint32_t bytes) { return reallocate(block, bytes) ? *block : 0; }
void release_block(addr* block) { release(block); }

// The C library in each file has a pool of its own for small blocks. One heap for all of them instead.
addr heap_alloc(uint32_t n) { return guest::alloc((size_t(n) + 15) & ~size_t(15), false); }
addr heap_calloc(uint32_t n, uint32_t size) { return guest::alloc(size_t(n) * size, true); }
addr heap_realloc(addr p, uint32_t n) {
    if (p && !n) { guest::free(p); return 0; }
    return guest::realloc(p, (size_t(n) + 15) & ~size_t(15), false);
}
void heap_free(addr p) { guest::free(p); }
uint32_t heap_size(addr p) { return uint32_t(guest::alloc_size(p)); }

constexpr port::Binding kTable[] = {
    port::bind_library<&heap_alloc>("hooligans", 0x49da00, "heap_alloc"),
    port::bind_library<&heap_alloc>("logix", 0x1006a510, "heap_alloc"),
    port::bind_library<&heap_alloc>("xiiiconnection", 0x10004bf0, "heap_alloc"),
    port::bind_library<&heap_alloc>("xiiigame", 0x10020310, "heap_alloc"),
    port::bind_library<&heap_calloc>("hooligans", 0x4acb80, "heap_calloc"),
    port::bind_library<&heap_calloc>("logix", 0x100773f0, "heap_calloc"),
    port::bind_library<&heap_calloc>("xiiiconnection", 0x10007b80, "heap_calloc"),
    port::bind_library<&heap_calloc>("xiiigame", 0x1002d5e0, "heap_calloc"),
    port::bind_library<&heap_realloc>("hooligans", 0x49f1d0, "heap_realloc"),
    port::bind_library<&heap_realloc>("logix", 0x1006ae90, "heap_realloc"),
    port::bind_library<&heap_realloc>("xiiigame", 0x10020f40, "heap_realloc"),
    port::bind_library<&heap_free>("hooligans", 0x49d8d0, "heap_free"),
    port::bind_library<&heap_free>("logix", 0x1006ae20, "heap_free"),
    port::bind_library<&heap_free>("xiiiconnection", 0x10003790, "heap_free"),
    port::bind_library<&heap_free>("xiiigame", 0x10020380, "heap_free"),
    port::bind_library<&heap_size>("hooligans", 0x4abf70, "heap_size"),
    port::bind_library<&heap_size>("logix", 0x1006e590, "heap_size"),
    port::bind<&resize>("hooligans", 0x448430, "Array::resize"),
    port::bind<&resize>("logix", 0x1005ed20, "Array::resize"),
    port::bind<&reserve>("hooligans", 0x448240, "Array::reserve"),
    port::bind<&reserve>("logix", 0x1005eb30, "Array::reserve"),
    port::bind<&remove>("hooligans", 0x4485c0, "Array::remove"),
    port::bind<&remove>("logix", 0x1005eeb0, "Array::remove"),
    port::bind<&grow_pointers>("hooligans", 0x47bec0, "Array::grow_pointers"),
    port::bind<&grow_pointers>("logix", 0x10008900, "Array::grow_pointers"),
    port::bind<&reserve_pointers>("hooligans", 0x436a30, "Array::reserve_pointers"),
    port::bind<&reserve_pointers>("logix", 0x1001a5e0, "Array::reserve_pointers"),
    port::bind<&reallocate_block, Cdecl>("hooligans", 0x44a6d0, "reallocate"),
    port::bind<&reallocate_block, Cdecl>("logix", 0x1005f070, "reallocate"),
    port::bind<&release_block, Cdecl>("hooligans", 0x44a7d0, "release"),
    port::bind<&release_block, Cdecl>("logix", 0x1005f170, "release"),
    port::bind<&release_block, Cdecl>("xiiigame", 0x1001cdc0, "release"),
};
} // namespace
std::span<const port::Binding> bindings() { return kTable; }
} // namespace hgn::base
