#pragma once
// Arrays of pointers that are sorted with a function of the program.
#include "base/array.h"

namespace hgn::play::arrays {
using base::Array;
using port::addr;
inline constexpr int32_t kSize = sizeof(addr), kGrowth = 16;

template <class T> T* at(const Array& a, int32_t i) { return guest::ptr<T>(guest::ref<addr>(a.data.value + uint32_t(i) * kSize)); }
template <class T> Array* construct(Array* a, addr destroy, addr compare, addr compare_key) {
    *a = {};
    a->compare = compare;
    a->compare_key = compare_key;
    a->step = kGrowth;
    a->reserve(0, kSize);
    a->destroy = destroy;
    return a;
}
inline void insert_at(Array& a, int32_t place, addr element) {
    a.insert(place, 1, kSize);
    guest::ref<addr>(a.data.value + uint32_t(place) * kSize) = element;
}
inline void insert_sorted(Array& a, const void* element) {
    const port::Temporary<addr> wanted;
    *wanted = guest::to_guest(element);
    int32_t place = 0;
    a.find_sorted(&Array::compare, &*wanted, a.data.get(), a.count, kSize, &place);
    insert_at(a, place, *wanted);
}
inline void remove(Array& a, const void* element) {
    const port::Temporary<addr> wanted;
    *wanted = guest::to_guest(element);
    int32_t place;
    a.remove(a.find(&*wanted, a.data.get(), a.count, kSize, &place) ? place : -1, 1, kSize);
}
} // namespace hgn::play::arrays
