#pragma once
// Uses our functions inside the running original, and compares them with it. Developer builds only.
//
//   HGN_PORT=native|check|original   native (default) uses the C++ functions, original leaves the game alone. In check mode both versions
//                                    run from the same state and everything they changed is compared
//   HGN_KEEP_FILES=1                 native, but inside the original files instead of without them
//   HGN_PORT_ONLY=name,name          only these functions, and all library functions
//   HGN_PORT_SAMPLES=64              comparisons for each doubling of the calls of a function; 4 is quick, 64 is for results that count
//   HGN_PORT_REPORT=FILE             one line per function at the end: calls, compared, skipped, different
#include "port/port.h"

namespace hgn::port {
enum class Mode : uint8_t { Native, Check, Original };
Mode mode_from_environment();
void install(std::span<const Binding>, Mode);
struct Total { uint32_t functions = 0, library = 0, compared = 0, different = 0, never_compared = 0, never_called = 0, undeclared = 0; }; // functions: without library
Total report();                                    // logs the summary of check mode and writes HGN_PORT_REPORT
} // namespace hgn::port
