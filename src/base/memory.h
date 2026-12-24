#pragma once
// Memory blocks of the game, for objects that original code still shares with ours.
#include "port/port.h"

namespace hgn::base {
bool reallocate(void* block, uint32_t bytes);     // block: address of a pointer. On failure the block is given back and the pointer is 0
void release(void* block);                        // gives the block back and sets the pointer to 0
port::addr replace_block(port::addr* block, uint32_t bytes); // gives the old block back and gets a new one; 0 bytes: none
port::addr allocate(uint32_t bytes);              // like new: the content is not cleared
} // namespace hgn::base
