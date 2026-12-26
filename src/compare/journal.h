#pragma once
// Records which pages of guest memory a piece of code writes, so that it can be undone and compared. Development only.
#include "runtime/guest.h"
#include <span>
#include <vector>

namespace hgn::port {
using guest::addr;
struct Range { addr first, last; };                       // [first, last)
struct Difference { addr at; uint8_t original, native; };

class Journal {
public:
    // Starts recording. `ignored` is the unused part of the calling thread's stack, which every call fills with garbage.
    static bool begin(Range ignored);
    static void rewind();                                  // keeps what was written as the first result, restores the start and records again
    static std::vector<Difference> finish(size_t limit);   // compares with the first result and leaves the first result in memory
    static void stop();                                    // stops recording and keeps what was written
    static bool foreign_write();                           // another thread wrote meanwhile: the comparison means nothing
    static bool active();
};
} // namespace hgn::port
