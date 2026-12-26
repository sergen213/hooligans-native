#pragma once
#include <cstdint>

namespace hgn::win32 {
// The file functions behind CreateFileA, for the multimedia file API. Negative results are errors.
uint32_t file_open(const char* guest_name, uint32_t access, uint32_t disposition); // kInvalidHandle on failure
int64_t file_read(uint32_t handle, void* to, uint32_t bytes);
int64_t file_write(uint32_t handle, const void* from, uint32_t bytes);
int64_t file_seek(uint32_t handle, int32_t to, uint32_t origin);
} // namespace hgn::win32
