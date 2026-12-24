#include "base/memory.h"

namespace hgn::base {
bool reallocate(void* block, uint32_t bytes) {
    if (!block) return false;
    auto& p = *static_cast<port::addr*>(block);
    if (const port::addr moved = guest::realloc(p, (bytes + 15) & ~15u, false)) { p = moved; return true; }
    release(block);
    return false;
}
void release(void* block) {
    if (!block) return;
    auto& p = *static_cast<port::addr*>(block);
    if (p) guest::free(p);
    p = 0;
}
} // namespace hgn::base
