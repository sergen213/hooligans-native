#pragma once
// Memory blocks of the game, for objects that original code still shares with ours.
#include "port/port.h"

namespace hgn::base {
bool reallocate(void* block, uint32_t bytes);     // block: address of a pointer. On failure the block is given back and the pointer is 0
void release(void* block);                        // gives the block back and sets the pointer to 0
} // namespace hgn::base
