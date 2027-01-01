#include "image/bindings.h"
#include "image/image.h"
#include <array>
#include <bit>
#include <numbers>
#include <utility>

namespace hgn::image {
namespace {
constexpr double kProduct = std::numbers::pi * (1.0 / 180.0);
constexpr double kQuotient = std::numbers::pi / 180.0;
static_assert(std::bit_cast<uint64_t>(kProduct) == 0x3f91df46a2529d39);
static_assert(std::bit_cast<uint64_t>(kQuotient) == 0x3f91df46a2529d39);
} // namespace

// Each translation unit has its own copy. The startup table names the jumps, not their targets.
constexpr DoubleInitializer kRadians[] = {
    {0x471e50, 0x547268, kProduct},
    {0x472310, 0x5472d0, kProduct},
    {0x472940, 0x547370, kProduct},
    {0x472a60, 0x547810, kProduct},
    {0x472e70, 0x547818, kProduct},
    {0x4737c0, 0x547838, kProduct},
    {0x473b80, 0x547850, kProduct},
    {0x488820, 0x548318, kQuotient},
    {0x4b2ee0, 0x548ed8, kProduct},
    {0x4b4370, 0x548ee0, kProduct},
    {0x4b4550, 0x548ee8, kProduct},
};

namespace {
template <size_t I> void set_radians() {
    const auto& program = *guest::find_module(kHooligans.module);
    kRadians[I].run(program.base - program.preferred);
}
constexpr auto kBindings = []<size_t... I>(std::index_sequence<I...>) {
    return std::array{port::bind<&set_radians<I>, port::Convention::Cdecl>("hooligans", kRadians[I].entry, "set_radians")...};
}(std::make_index_sequence<std::size(kRadians)>{});
} // namespace

std::span<const port::Binding> bindings() { return kBindings; }
} // namespace hgn::image
