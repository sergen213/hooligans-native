// The file functions of Windows on the game's drive (platform/drive.h).
#include "compare/win32/files.h"
#include "compare/win32/internal.h"
#include "platform/drive.h"
#include <deque>
#include <sys/stat.h>

namespace hgn::win32 {
namespace {
bool fail(uint32_t e) { set_last_error(e); return false; }
bool done(bool good) { if (!good) set_last_error(platform::file_error()); return good; }

class FileObject final : public Object {
public:
    explicit FileObject(std::unique_ptr<platform::DriveFile> f) : file(std::move(f)) {}
    const std::unique_ptr<platform::DriveFile> file;
};
auto file_of(uint32_t h) { return handles().as<FileObject>(h); }

uint32_t CreateFileA(const char* name, uint32_t access, uint32_t, uint32_t, uint32_t disposition, uint32_t, uint32_t) {
    constexpr uint32_t kCreateAlways = 2, kOpenExisting = 3;
    if (!name || (disposition != kCreateAlways && disposition != kOpenExisting)) { set_last_error(87); return kInvalidHandle; }
    const auto how = !(access & 0x40000000) ? platform::Access::Read : access & 0x80000000 ? platform::Access::Both : platform::Access::Write;
    auto file = platform::DriveFile::open(name, how, disposition == kCreateAlways);
    if (!file) { set_last_error(platform::file_error()); return kInvalidHandle; }
    set_last_error(0);
    return handles().add(new FileObject(std::move(file)));
}
uint32_t transfer(int64_t bytes, uint32_t* count) {
    if (count) *count = uint32_t(std::max<int64_t>(bytes, 0));
    return done(bytes >= 0);
}
uint32_t ReadFile(uint32_t h, void* buffer, uint32_t n, uint32_t* count, uint32_t) {
    const auto f = file_of(h);
    if (count) *count = 0;
    return f ? transfer(f->file->read(buffer, n), count) : fail(6);
}
uint32_t WriteFile(uint32_t h, const void* buffer, uint32_t n, uint32_t* count, uint32_t) {
    const auto f = file_of(h);
    if (count) *count = 0;
    return f ? transfer(f->file->write(buffer, n), count) : fail(6);
}
uint32_t SetFilePointer(uint32_t h, int32_t low, int32_t* high, uint32_t method) {
    const auto f = file_of(h);
    if (!f) { set_last_error(6); return ~0u; }
    const int64_t at = f->file->seek(high ? (int64_t(*high) << 32) | uint32_t(low) : low, method == 0 ? SEEK_SET : method == 1 ? SEEK_CUR : SEEK_END);
    if (!done(at >= 0)) return ~0u;
    if (high) *high = int32_t(at >> 32);
    set_last_error(0);
    return uint32_t(at);
}
uint32_t SetEndOfFile(uint32_t h) { const auto f = file_of(h); return f && f->file->truncate(); }
uint32_t FlushFileBuffers(uint32_t h) { const auto f = file_of(h); return f && f->file->sync(); }
uint32_t GetFileType(uint32_t h) { const auto f = file_of(h); return f ? 1 : 0; }
uint32_t GetFileSize(uint32_t h, uint32_t* high) {
    const auto f = file_of(h);
    if (!f) { set_last_error(6); return ~0u; }
    const int64_t at = f->file->seek(0, SEEK_CUR), size = f->file->seek(0, SEEK_END);
    f->file->seek(at, SEEK_SET);
    if (high) *high = uint32_t(size >> 32);
    return uint32_t(size);
}
uint32_t GetStdHandle(uint32_t) { return 0; }
uint32_t SetStdHandle(uint32_t, uint32_t) { return 1; }
uint32_t SetHandleCount(uint32_t n) { return n; }

uint32_t attributes(const struct stat& st) { return S_ISDIR(st.st_mode) ? 0x10 : 0x20; }
uint32_t GetFileAttributesA(const char* name) {
    struct stat st;
    if (name && ::stat(platform::host_path(name, false).c_str(), &st) == 0) return attributes(st);
    set_last_error(2);
    return ~0u;
}
uint32_t SetFileAttributesA(const char* name, uint32_t) { return GetFileAttributesA(name) != ~0u; }
uint32_t DeleteFileA(const char* name) { return done(platform::remove_file(name)); }
uint32_t MoveFileA(const char* from, const char* to) { return done(platform::rename_file(from, to)); }
uint32_t CopyFileA(const char*, const char*, uint32_t) { return fail(120); }  // only for functions that nobody calls
uint32_t CreateDirectoryA(const char*, uint32_t) { return fail(120); }
uint32_t SetCurrentDirectoryA(const char*) { return fail(120); }
uint32_t give(std::string_view s, char* out, uint32_t n) { if (n > s.size()) std::memcpy(out, s.data(), s.size() + 1); return uint32_t(n > s.size() ? s.size() : s.size() + 1); }
uint32_t GetCurrentDirectoryA(uint32_t n, char* out) { return give(platform::kProgramFolder, out, n); }
uint32_t GetSystemDirectoryA(char* out, uint32_t n) { return give("C:\\WINDOWS\\SYSTEM32", out, n); }
uint32_t GetWindowsDirectoryA(char* out, uint32_t n) { return give(platform::kSystemFolder, out, n); }

#pragma pack(push, 1)
struct FindData { uint32_t attributes; uint64_t created, accessed, written; uint32_t size_high, size_low, reserved[2]; char name[260], alternate[14]; };
struct SystemTime { uint16_t year, month, weekday, day, hour, minute, second, ms; };
#pragma pack(pop)
static_assert(sizeof(FindData) == 318);
constexpr uint64_t kUnixEpoch = 116444736000000000ULL;

class FindObject final : public Object { public: std::string folder; std::deque<std::string> names; };
void next_entry(FindObject& f, FindData* out) {
    const std::string name = f.names.front();
    f.names.pop_front();
    std::memset(out, 0, sizeof *out);
    std::strncpy(out->name, name.c_str(), sizeof out->name - 1);
    struct stat st;
    if (::stat(platform::host_path(f.folder + name, false).c_str(), &st) != 0) return;
    out->attributes = attributes(st);
    const auto time = [](const timespec& t) { return kUnixEpoch + uint64_t(t.tv_sec) * 10'000'000 + uint64_t(t.tv_nsec) / 100; };
    out->created = out->written = time(st.st_mtim);
    out->accessed = time(st.st_atim);
    out->size_low = uint32_t(st.st_size); out->size_high = uint32_t(uint64_t(st.st_size) >> 32);
}
uint32_t FindFirstFileA(const char* pattern, FindData* out) {
    auto names = platform::list_folder(pattern);
    if (names.empty()) { set_last_error(platform::file_error()); return kInvalidHandle; }
    auto* found = new FindObject;
    const std::string_view p(pattern);
    found->folder = p.substr(0, p.find_last_of("\\/") + 1);
    found->names.assign(names.begin(), names.end());
    next_entry(*found, out);
    return handles().add(found);
}
uint32_t FindNextFileA(uint32_t h, FindData* out) {
    auto f = handles().as<FindObject>(h);
    if (!f) return fail(6);
    if (f->names.empty()) return fail(18);
    next_entry(*f.p, out);
    return 1;
}
uint32_t FindClose(uint32_t h) { return handles().close(h); }
uint32_t FileTimeToLocalFileTime(const uint64_t* in, uint64_t* out) {
    const time_t t = time_t((*in - kUnixEpoch) / 10'000'000);
    tm v; localtime_r(&t, &v);
    *out = *in + uint64_t(int64_t(v.tm_gmtoff) * 10'000'000);
    return 1;
}
uint32_t FileTimeToSystemTime(const uint64_t* in, SystemTime* s) {
    const time_t t = time_t((*in - kUnixEpoch) / 10'000'000);
    tm v; gmtime_r(&t, &v);
    *s = {uint16_t(v.tm_year + 1900), uint16_t(v.tm_mon + 1), uint16_t(v.tm_wday), uint16_t(v.tm_mday), uint16_t(v.tm_hour), uint16_t(v.tm_min), uint16_t(v.tm_sec), uint16_t(*in / 10'000 % 1000)};
    return 1;
}
} // namespace

uint32_t file_open(const char* name, uint32_t access, uint32_t disposition) { return CreateFileA(name, access, 0, 0, disposition, 0, 0); }
int64_t file_read(uint32_t h, void* to, uint32_t n) { uint32_t count; return ReadFile(h, to, n, &count, 0) ? int64_t(count) : -1; }
int64_t file_write(uint32_t h, const void* from, uint32_t n) { uint32_t count; return WriteFile(h, from, n, &count, 0) ? int64_t(count) : -1; }
int64_t file_seek(uint32_t h, int32_t to, uint32_t origin) { const uint32_t r = SetFilePointer(h, to, nullptr, origin); return r == ~0u ? -1 : int64_t(r); }
std::filesystem::path host_path(std::string_view guest, bool for_write) { return platform::host_path(guest, for_write); }

void register_files() {
    constexpr const char* k = "kernel32";
    HGN_EXPORT(k, CreateFileA); HGN_EXPORT(k, ReadFile); HGN_EXPORT(k, WriteFile); HGN_EXPORT(k, SetFilePointer); HGN_EXPORT(k, SetEndOfFile);
    HGN_EXPORT(k, FlushFileBuffers); HGN_EXPORT(k, GetFileType); HGN_EXPORT(k, GetFileSize); HGN_EXPORT(k, GetStdHandle); HGN_EXPORT(k, SetStdHandle); HGN_EXPORT(k, SetHandleCount);
    HGN_EXPORT(k, GetFileAttributesA); HGN_EXPORT(k, SetFileAttributesA); HGN_EXPORT(k, DeleteFileA); HGN_EXPORT(k, CreateDirectoryA); HGN_EXPORT(k, CopyFileA); HGN_EXPORT(k, MoveFileA);
    HGN_EXPORT(k, SetCurrentDirectoryA); HGN_EXPORT(k, GetCurrentDirectoryA); HGN_EXPORT(k, GetSystemDirectoryA); HGN_EXPORT(k, GetWindowsDirectoryA);
    HGN_EXPORT(k, FindFirstFileA); HGN_EXPORT(k, FindNextFileA); HGN_EXPORT(k, FindClose);
    HGN_EXPORT(k, FileTimeToLocalFileTime); HGN_EXPORT(k, FileTimeToSystemTime);
}
} // namespace hgn::win32
