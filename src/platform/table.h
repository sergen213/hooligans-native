#pragma once
// The program keeps our objects in 32-bit fields, so each has a number; 0 is none. Only the thread of the game uses these tables.
#include <cstdint>
#include <memory>
#include <vector>

namespace hgn::platform {
template <class T> class Table {
public:
    uint32_t add(std::unique_ptr<T> object) {
        if (!object) return 0;
        size_t i = 0;
        while (i < objects_.size() && objects_[i]) ++i;
        if (i == objects_.size()) objects_.emplace_back();
        objects_[i] = std::move(object);
        return uint32_t(i + 1);
    }
    T* get(uint32_t number) const { return number - 1 < objects_.size() ? objects_[number - 1].get() : nullptr; }
    std::unique_ptr<T> remove(uint32_t number) { return get(number) ? std::move(objects_[number - 1]) : nullptr; }
private:
    std::vector<std::unique_ptr<T>> objects_;
};
} // namespace hgn::platform
