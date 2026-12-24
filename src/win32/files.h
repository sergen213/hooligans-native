#pragma once
#include <filesystem>
#include <string>

namespace hgn::win32 {
// Files the game rewrites below "Save" are written to a temporary file and replace the old one when they are closed.
// The check sees the complete temporary file; returning false keeps the old one.
using CommitCheck = bool (*)(const std::string& name /* relative, backslashes */, const std::filesystem::path& file, std::string& why);
void set_commit_check(CommitCheck);
// The file functions behind CreateFileA, for the multimedia file API. Negative results are errors.
uint32_t file_open(const char* guest_name, uint32_t access, uint32_t disposition); // kInvalidHandle on failure
int64_t file_read(uint32_t handle, void* to, uint32_t bytes);
int64_t file_write(uint32_t handle, const void* from, uint32_t bytes);
int64_t file_seek(uint32_t handle, int32_t to, uint32_t origin);
void remove_partial_saves(); // leftovers of a killed process
} // namespace hgn::win32
