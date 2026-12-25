#include "platform/files.h"
#include "platform/drive.h"
#include "platform/table.h"
#include <algorithm>
#include <cstdio>

namespace hgn::platform {
namespace {
constexpr uint32_t kBuffer = 65536;
class File {
public:
    explicit File(std::unique_ptr<DriveFile> file) : file_(std::move(file)) {}
    ~File() { flush(); }

    int64_t read(uint8_t* to, uint32_t bytes) {
        if (!flush()) return -1;
        uint32_t done = 0;
        while (done < bytes) {
            const int64_t at = position_ - start_;
            if (at >= 0 && at < int64_t(kept_.size())) {
                const uint32_t n = std::min(bytes - done, uint32_t(int64_t(kept_.size()) - at));
                std::memcpy(to + done, kept_.data() + at, n);
                done += n;
                position_ += n;
                continue;
            }
            if (file_->seek(position_, SEEK_SET) < 0) return -1;
            if (bytes - done >= kBuffer) {        // much at once goes straight through
                const int64_t n = file_->read(to + done, bytes - done);
                if (n < 0) return -1;
                position_ += n;
                return done + n;
            }
            kept_.resize(kBuffer);
            const int64_t n = file_->read(kept_.data(), kBuffer);
            kept_.resize(size_t(std::max<int64_t>(n, 0)));
            start_ = position_;
            if (n < 0) return -1;
            if (n == 0) break;
        }
        return done;
    }
    int64_t write(const uint8_t* from, uint32_t bytes) {
        kept_.clear();
        if (position_ != waiting_at_ + int64_t(waiting_.size()) && !flush()) return -1;
        if (waiting_.empty()) waiting_at_ = position_;
        waiting_.insert(waiting_.end(), from, from + bytes);
        position_ += bytes;
        return waiting_.size() < kBuffer || flush() ? int64_t(bytes) : -1;
    }
    int64_t seek(int32_t to, uint32_t from) {
        if (from == kFromStart) return position_ = to;
        if (from == kFromHere) return position_ += to;
        if (!flush()) return -1;
        const int64_t at = file_->seek(to, SEEK_END);
        return at < 0 ? -1 : position_ = at;
    }
    bool flush() {
        if (waiting_.empty()) return true;
        const bool good = file_->seek(waiting_at_, SEEK_SET) >= 0 && file_->write(waiting_.data(), uint32_t(waiting_.size())) >= 0;
        waiting_.clear();
        return good;
    }
    bool truncate() { kept_.clear(); return flush() && file_->seek(position_, SEEK_SET) >= 0 && file_->truncate(); }
private:
    std::unique_ptr<DriveFile> file_;
    int64_t position_ = 0;
    std::vector<uint8_t> kept_, waiting_;          // read before, not written yet
    int64_t start_ = 0, waiting_at_ = 0;           // their places in the file
};
Table<File> g_files;
} // namespace

addr open_file(const char* name, uint32_t mode, uint32_t how, uint32_t) {
    if (!name || !*name) return 0;
    const Access access = mode == kRead ? Access::Read : mode == kWrite ? Access::Write : Access::Both;
    const bool create = how == kCreate || (how != kExisting && host_path(name, false).empty());
    auto file = DriveFile::open(name, access, create);
    return file ? g_files.add(std::make_unique<File>(std::move(file))) : 0;
}
bool close_file(addr file) { return g_files.remove(file) != nullptr; }
bool read_file(addr file, void* to, uint32_t bytes, uint32_t* done) {
    if (!file) { *done = 0; return false; }
    File* const f = g_files.get(file);
    *done = uint32_t(f && int32_t(bytes) >= 0 ? f->read(static_cast<uint8_t*>(to), bytes) : -1);
    return *done != 0;
}
bool write_file(addr file, const void* from, uint32_t bytes, uint32_t* done) {
    if (!file) return false;
    File* const f = g_files.get(file);
    *done = uint32_t(f && int32_t(bytes) >= 0 ? f->write(static_cast<const uint8_t*>(from), bytes) : -1);
    return *done != 0;
}
int32_t seek_file(addr file, int32_t to, uint32_t from) { File* const f = g_files.get(file); return f ? int32_t(f->seek(to, from)) : -1; }
bool flush_file(addr file) { File* const f = g_files.get(file); return f && f->flush(); }
bool truncate_file(addr file) { File* const f = g_files.get(file); return f && f->truncate(); }
uint32_t get_file_error() { return file_error(); }
} // namespace hgn::platform
