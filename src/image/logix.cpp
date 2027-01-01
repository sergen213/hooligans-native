// Logix.dll, the simulation.
#include "image/image.h"

namespace hgn::image {
namespace {
#include "image/logix_tables.inc"

constexpr uint32_t kPointer = 4, kArray = 28;
constexpr Variable kVariables[] = {
    {0x100c4188, kPointer, "the simulation"}, {0x100c2174, kPointer, "the simulation, for things"}, {0x100c2170, kPointer, "the map, for things"},
    {0x100c4540, kPointer, "the sectors, for ways"}, {0x100c4544, kPointer, "the cells, for ways"},
    {0x100c2178, kPointer, "moves of things"}, {0x100c15b8, kPointer, "moves of units"}, {0x100c12a0, kPointer, "moves of buildings"}, {0x100c1b28, kPointer, "moves of cars"},
    {0x100c1af0, kPointer, "shared train move"}, {0x100c1af4, 4, "shared train move initialized"},
    {0x100b9e6c, 4, "best weapons that shops sell", 3}, {0x100c418c, 4, "milliseconds of the last step"}, {0x100c42a0, 4, "state of the random numbers"},
    {0x100c41b8, kPointer, "class that was registered last"}, {0x100c41bc, kPointer, "property that was registered last"},
    {0x100c37e8, kArray, "level editor value list"}, {0x100c38e0, kArray, "level editor name list"}, {0x100c3628, 4, "level editor list closure flags"},
};
constexpr Import kImports[] = {{0x100c623c, "XIIIGame.dll", "?GetSystemUpTime@@YAIXZ"}};
} // namespace
const Description kLogix{
    .module = "logix", .preferred = 0x10000000, .code_end = 0x10084000, .free = 0x100c7000, .end = 0x100dc000,
    .types = kTypes, .tables = kTables, .short_tables = kShortTables, .variables = kVariables, .imports = kImports, .exports = kExports,
};
} // namespace hgn::image
