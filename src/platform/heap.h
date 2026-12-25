#pragma once
// Blocks that the program sees: its addresses have 32 bits. Sizes are rounded as the library of the original does it.
#include "port/port.h"

namespace hgn::platform {
using port::addr;
using port::Ptr;
inline addr allocate(uint32_t bytes) { return guest::alloc((bytes + 15) & ~15u, false); } // not cleared
inline void release(addr& block) { if (block) guest::free(block); block = 0; }
template <class T> void release(Ptr<T>& block) { release(block.value); }
template <class T> T* make() { const addr a = allocate(sizeof(T)); return a ? ::new (guest::ptr(a)) T{} : nullptr; }
inline addr copy_of(std::string_view text) {
    const addr a = allocate(uint32_t(text.size()) + 1);
    if (a) { std::memcpy(guest::ptr(a), text.data(), text.size()); guest::ref<char>(a + addr(text.size())) = 0; }
    return a;
}
} // namespace hgn::platform
