#pragma once
// Arrays of whole numbers in the memory of the game.
#include "base/array.h"
#include <cstring>

namespace hgn::logic {
struct Numbers : base::Array {
    int32_t* begin() const { return reinterpret_cast<int32_t*>(data.get()); }
    int32_t* end() const { return begin() + count; }
    int32_t& operator[](int32_t i) const { return begin()[i]; }

    void set_count(int32_t n) { reserve(n, 4); }  // new places hold 0
    void clear() { reserve(0, 4); }
    void append(int32_t v) { if (resize(count + 1, 4)) end()[-1] = v; }
    void erase(int32_t place) { remove(place, 1, 4); }

    // For sorted arrays. place: where the value is or belongs.
    bool find(int32_t v, int32_t& place) const {
        int32_t low = 0, high = count - 1;
        while (low <= high) {
            place = (low + high) / 2;
            const int32_t found = (*this)[place];
            if (v == found) return true;
            if (v < found) high = place - 1;
            else low = place + 1;
        }
        place = low;
        return false;
    }
    void insert(int32_t place, int32_t v) {
        if (place < 0 || place > count || !Array::insert(place, 1, 4)) return;
        (*this)[place] = v;
    }
};
static_assert(sizeof(Numbers) == sizeof(base::Array));
} // namespace hgn::logic
