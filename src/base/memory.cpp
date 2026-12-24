#include "base/memory.h"

namespace hgn::base {
using port::addr;
namespace {
constexpr uint32_t rounded(uint32_t bytes) { return (bytes + 15) & ~15u; }
}
bool reallocate(void* block, uint32_t bytes) {
    if (!block) return false;
    auto& p = *static_cast<addr*>(block);
    if (const addr moved = guest::realloc(p, rounded(bytes), false)) { p = moved; return true; }
    release(block);
    return false;
}
void release(void* block) {
    if (!block) return;
    auto& p = *static_cast<addr*>(block);
    if (p) guest::free(p);
    p = 0;
}
addr replace_block(addr* block, uint32_t bytes) {
    if (!block) return 0;
    release(block);
    return bytes ? *block = allocate(bytes) : 0;
}
addr allocate(uint32_t bytes) { return guest::alloc(rounded(bytes), false); }
} // namespace hgn::base
