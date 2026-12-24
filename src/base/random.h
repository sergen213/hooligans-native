#pragma once
// Random numbers. The program and the simulation have a generator each: s = (s + 1) * 251 mod 0x100002b.
#include "base/library.h"

namespace hgn::base {
class Random {
public:
    explicit Random(const Library& library) : m_state(&guest::ref<uint32_t>(library.at(library.random_state))) {}
    uint32_t state() const { return *m_state; }
    uint32_t seed(uint32_t value) { return *m_state = value % kModulus; }
    uint32_t next() { return *m_state = (*m_state + 1) * 251 % kModulus; }
    int32_t up_to(int32_t last);                  // 0 to `last`, both included; last may be negative
    int32_t between(int32_t first, int32_t last) { return up_to(last - first) + first; }
    int32_t around_middle(int32_t first, int32_t last) { // two draws: numbers in the middle are more likely
        const int32_t half = (last - first) / 2, one = up_to(half);
        return one + up_to(last - first - half) + first;
    }
    double fraction() { return next() * double(float(1.0 / kModulus)); } // 0 to 1

private:
    static constexpr uint32_t kModulus = 0x100002b;
    uint32_t* m_state;
};
} // namespace hgn::base
