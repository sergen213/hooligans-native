#include "base/array.h"
#include "base/memory.h"
#include <cstring>

namespace hgn::base {
void Array::end_elements(int32_t first, int32_t n, int32_t size) { // last one first
    for (int32_t i = first + n - 1; destroy && i >= first; --i)
        port::Original<void(void*, int32_t, int32_t)>::call(destroy, port::Convention::Cdecl, &data, i, size);
}
void Array::clear(int32_t first, int32_t n, int32_t size) { std::memset(data.get() + first * size, 0, size_t(n) * size_t(size)); }

bool Array::resize(int32_t wanted, int32_t size) {
    if (wanted < 0 || wanted > capacity) return reserve(wanted, size);
    if (wanted < count) {
        end_elements(wanted, count - wanted, size);
        clear(wanted, count - wanted, size);
    } else if (wanted > count) clear(count, wanted - count, size);
    count = wanted;
    return true;
}
bool Array::reserve(int32_t wanted, int32_t size) {
    if (wanted <= 0) {
        if (count > 0) {
            end_elements(0, count, size);
            clear(0, count, size);
        }
        release(&data);
        count = capacity = 0;
        return false;
    }
    const int32_t room = (wanted + step - 1) / step * step;
    if (room == capacity) return resize(wanted, size);
    if (wanted < count) {                         // the memory block itself never shrinks
        end_elements(wanted, count - wanted, size);
        clear(wanted, count - wanted, size);
    } else if (wanted == count) return true;      // the original leaves the old capacity here
    else {
        if (!reallocate(&data, uint32_t(room * size))) return false;
        clear(count, wanted - count, size);
    }
    capacity = room;
    count = wanted;
    return true;
}
bool Array::remove(int32_t first, int32_t n, int32_t size) {
    if (n <= 0 || first < 0 || first + n > count) return false;
    end_elements(first, n, size);
    const int32_t behind = (capacity - first - n) * size; // moves the unused room as well
    if (behind > 0) std::memmove(data.get() + first * size, data.get() + (first + n) * size, size_t(behind));
    clear(count - n, n, size);
    count -= n;
    return true;
}
} // namespace hgn::base
