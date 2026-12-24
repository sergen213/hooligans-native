#pragma once
// The growable array of the game's own library (tCollection), used by the program and by the simulation.
#include "port/port.h"

namespace hgn::base {
using port::addr;

// Elements are raw memory of a fixed size. New ones are zero, and removed ones leave zeros behind.
struct Array {
    addr destroy;                                 // void (void** data, int index, int size), called for elements that go away; 0 = none
    addr copy, compare;
    port::Ptr<uint8_t> data;
    int32_t capacity, count, step;                // capacity grows in multiples of step

    bool resize(int32_t wanted, int32_t size);    // keeps the capacity when it is large enough
    bool reserve(int32_t wanted, int32_t size);   // sets the capacity as well; 0 or less empties the array and returns false
    bool remove(int32_t first, int32_t n, int32_t size);

private:
    void end_elements(int32_t first, int32_t n, int32_t size);
    void clear(int32_t first, int32_t n, int32_t size);
};
static_assert(sizeof(Array) == 28 && offsetof(Array, data) == 12);
} // namespace hgn::base
