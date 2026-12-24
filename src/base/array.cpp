#include "base/array.h"
#include "base/memory.h"
#include "base/object.h"
#include <algorithm>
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
bool Array::insert(int32_t first, int32_t n, int32_t size) {
    if (n <= 0) return false;
    const int32_t before = count;
    if (before + n > capacity) {
        if (!reserve(before + n, size)) return false;
        count = before;
    }
    if (const int32_t behind = (capacity - first - n) * size; behind > 0)
        std::memmove(data.get() + (first + n) * size, data.get() + first * size, size_t(behind));
    clear(first, n, size);
    count += n;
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

namespace {
int compare_with(addr function, const void* a, const void* b) { return port::Original<int(const void*, const void*)>::call(function, port::Convention::Cdecl, a, b); }
} // namespace
bool Array::find_sorted(Function which, const void* wanted, const void* table, int32_t n, int32_t size, int32_t* index) const {
    *index = 0;
    if (!wanted || !table || n <= 0 || size <= 0 || !(this->*which)) return false;
    const auto* const bytes = static_cast<const uint8_t*>(table);
    int32_t low = 0, high = n - 1, result = 0;
    while (low <= high) {
        *index = (low + high) / 2;
        result = compare_with(this->*which, wanted, bytes + *index * size);
        if (!result) return true;
        if (result < 0) high = *index - 1; else low = *index + 1;
    }
    if (result >= 0) *index = std::min(high + 1, n);
    return false;                                 // after "less" the index already is the place to insert
}
bool Array::find(const void* wanted, const void* table, int32_t n, int32_t size, int32_t* index) const {
    *index = 0;
    if (!wanted || !table || n <= 0 || size <= 0 || !compare) return false;
    for (; *index < n; ++*index) if (compare_with(compare, wanted, static_cast<const uint8_t*>(table) + *index * size) == 0) return true;
    return false;
}
bool Array::sort(void* table, int32_t n, int32_t size) const {
    if (!table || n <= 0 || size <= 0 || !compare) return false;
    sort_elements(static_cast<uint8_t*>(table), uint32_t(n), uint32_t(size), compare);
    return true;
}
void sort_elements(uint8_t* table, uint32_t n, uint32_t size, addr compare) {
    if (n < 2 || !size) return;
    const auto order = [&](const uint8_t* a, const uint8_t* b) { return compare_with(compare, a, b); };
    const auto swap = [&](uint8_t* a, uint8_t* b) { if (a != b) std::swap_ranges(a, a + size, b); };
    uint8_t *low = table, *high = table + (n - 1) * size;
    const uint32_t length = uint32_t(high - low) / size + 1;
    if (length <= 8) {                            // the largest element goes to the end, then again without it
        for (; high > low; high -= size) {
            uint8_t* largest = low;
            for (uint8_t* p = low + size; p <= high; p += size) if (order(p, largest) > 0) largest = p;
            swap(largest, high);
        }
        return;
    }
    swap(low + length / 2 * size, low);           // the middle one divides the rest
    uint8_t *left = low, *right = high + size;
    for (;;) {
        do left += size; while (left <= high && order(left, low) <= 0);
        do right -= size; while (right > low && order(right, low) >= 0);
        if (right < left) break;
        swap(left, right);
    }
    swap(low, right);
    if (right > low) sort_elements(low, uint32_t(right - low) / size, size, compare);
    if (left < high) sort_elements(left, uint32_t(high - left) / size + 1, size, compare);
}

void destroy_object_element(const addr* table, int32_t index, int32_t) { destroy_object(guest::ref<port::Ptr<Object>>(*table + uint32_t(index) * 4).get()); }
void clear_text_element(const addr* table, int32_t index, int32_t) {
    if (Text* const text = guest::ptr<Text>(*table + uint32_t(index) * sizeof(Text))) text->clear();
}
int compare_object_elements(const addr* a, const addr* b) {
    if (!a) return b != nullptr;
    return b ? guest::ptr<Object>(*a)->compare(guest::ptr<Object>(*b)) : -1;
}
int compare_text_elements(const addr* a, const addr* b) {
    if (!a) return b != nullptr;
    return b ? compare_text(guest::ptr<const char>(*a), guest::ptr<const char>(*b)) : -1;
}
int compare_key_with_object(const char* key, const addr* object) {
    if (!key) return object ? -1 : 0;
    return object ? -guest::ptr<Object>(*object)->compare_key(key) : 1;
}
} // namespace hgn::base
