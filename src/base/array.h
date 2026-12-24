#pragma once
// The growable array of the game's own library (tCollection), used by the program and by the simulation.
#include "port/port.h"

namespace hgn::base {
using port::addr;

// Elements are raw memory of a fixed size. New ones are zero, and removed ones leave zeros behind.
struct Array {
    addr destroy;                                 // void (void** data, int index, int size), called for elements that go away; 0 = none
    addr compare, compare_key;                    // int (const void* a or key, const void* b), for sort() and the searches
    port::Ptr<uint8_t> data;
    int32_t capacity, count, step;                // capacity grows in multiples of step

    bool resize(int32_t wanted, int32_t size);    // keeps the capacity when it is large enough
    bool reserve(int32_t wanted, int32_t size);   // sets the capacity as well; 0 or less empties the array and returns false
    bool insert(int32_t first, int32_t n, int32_t size); // room for n zeroed elements in front of `first`
    bool remove(int32_t first, int32_t n, int32_t size);

    // Searches in any table with the function of this array. `index` is where the element is, or where it belongs; false when it is missing.
    using Function = addr Array::*;               // compare, or compare_key
    bool find_sorted(Function, const void* wanted, const void* table, int32_t n, int32_t size, int32_t* index) const;
    bool find(const void* wanted, const void* table, int32_t n, int32_t size, int32_t* index) const;
    bool sort(void* table, int32_t n, int32_t size) const;

private:
    void end_elements(int32_t first, int32_t n, int32_t size);
    void clear(int32_t first, int32_t n, int32_t size);
};
// The original compiler's qsort: elements that compare equal end up in the same order as in the original.
void sort_elements(uint8_t* table, uint32_t n, uint32_t size, addr compare);

// Functions that arrays use for their elements.
void destroy_object_element(const addr* table, int32_t index, int32_t size); // the element is a pointer to a tObject
void clear_text_element(const addr* table, int32_t index, int32_t size);     // the element is a tString
int compare_object_elements(const addr* a, const addr* b);
int compare_text_elements(const addr* a, const addr* b);                // pointers to texts, or texts themselves
int compare_key_with_object(const char* key, const addr* object);

static_assert(sizeof(Array) == 28 && offsetof(Array, data) == 12);
} // namespace hgn::base
