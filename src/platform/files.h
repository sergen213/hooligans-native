#pragma once
// Files with a buffer, by number. File 0 is none: nothing happens.
#include "platform/heap.h"

namespace hgn::platform {
enum FileMode : uint32_t { kRead, kWrite, kReadWrite };
enum OpenMode : uint32_t { kExisting, kCreate, kExistingOrCreate };
enum SeekMode : uint32_t { kFromStart, kFromHere, kFromEnd };
addr open_file(const char* name, uint32_t mode, uint32_t how, uint32_t share); // share: who else may open it; not needed here
bool close_file(addr file);
// True also when an error made *done -1, a fault of the original.
bool read_file(addr file, void* to, uint32_t bytes, uint32_t* done);
bool write_file(addr file, const void* from, uint32_t bytes, uint32_t* done);
int32_t seek_file(addr file, int32_t to, uint32_t from);  // the new position, -1: error
bool flush_file(addr file);
bool truncate_file(addr file);                    // ends it at the current position
uint32_t get_file_error();

inline bool read_all(addr file, void* to, uint32_t bytes) { uint32_t done; return read_file(file, to, bytes, &done) && done == bytes; }
inline bool write_all(addr file, const void* from, uint32_t bytes) { uint32_t done; return write_file(file, from, bytes, &done) && done == bytes; }
} // namespace hgn::platform
