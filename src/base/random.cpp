#include "base/random.h"

namespace hgn::base {
int32_t Random::up_to(int32_t last) {
    const uint32_t value = next();
    return last >= 0 ? int32_t(value % (uint32_t(last) + 1)) : -int32_t(value % (1 - uint32_t(last)));
}
} // namespace hgn::base
