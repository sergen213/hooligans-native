#include "logic/classes.h"
#include <atomic>
#include <format>
#include <mutex>
#include <string_view>

namespace hgn::logic {
namespace {
constexpr size_t kClasses = size_t(Class::Count);
constexpr std::string_view kNames[kClasses] = {"HLTBank", "HLTBaricade", "HLUnitBiker", "HLTBuilding", "HLUnitBulch", "HLTCar", "HLUnitChick", "ContainerInfo", "HLTContainerThing", "HLTCup",
    "HLTDopeHouse", "HLTLvl11Fence", "HLUnitHardCore", "HLUnitHool", "HLUnitLeader", "Police", "HLTPub", "HLUnitRat", "HLUnitRaver", "MEUnit", "HLTSexShop", "HLUnitShopOwner", "HLUnitSuit", "HLTSuitHangout",
    "HLHighwayTraffic", "HLUnit", "UnitInfo", "HLTLoods", "HLTWeaponShop", "HLPoliceContainer", "HLTPushable", "HLTPushableThing", "HLUnitSupporter",
    "HLPropagatorFire", "HLPlayerPolice"};
constexpr int16_t kNot = INT16_MIN;
struct Shape {
    std::atomic<addr> table{0};
    int16_t where[kClasses];                      // from this part of the object to the wanted one
};
constexpr uint32_t kShapes = 1024;                // the original has 400 tables
Shape g_shapes[kShapes];

void describe(Shape& s, const void* object) {
    for (size_t c = 0; c < kClasses; ++c) {
        const addr part = base::part_of_class(object, std::format(".?AV{}@@", kNames[c]));
        s.where[c] = part ? int16_t(int32_t(part - guest::to_guest(object))) : kNot;
    }
}
const Shape& shape_of(const void* object) {
    const addr table = *static_cast<const addr*>(object);
    static std::mutex mutex;
    for (uint32_t i = table >> 3;; ++i) {
        Shape& s = g_shapes[i % kShapes];
        addr known = s.table.load(std::memory_order_acquire);
        if (known == table) return s;
        if (known) continue;
        std::lock_guard lock(mutex);
        known = s.table.load(std::memory_order_relaxed);
        if (!known) {
            describe(s, object);
            s.table.store(table, std::memory_order_release);
            return s;
        }
        if (known == table) return s;
    }
}
} // namespace

void* cast(void* object, Class wanted) {
    if (!object) return nullptr;
    const int16_t where = shape_of(object).where[size_t(wanted)];
    return where == kNot ? nullptr : static_cast<uint8_t*>(object) + where;
}
void initialize(Numbers& a) {
    a.destroy = 0;
    a.compare = compare_numbers();
    a.compare_key = 0;
    a.data = {};
    a.capacity = a.count = 0;
    a.step = 16;
}
} // namespace hgn::logic
