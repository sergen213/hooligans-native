#include "platform/drive.h"
#include "core/log.h"
#include "core/paths.h"
#include "platform/text.h"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <fnmatch.h>
#include <set>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

namespace fs = std::filesystem;
namespace hgn::platform {
namespace {
enum : uint32_t { kNotFound = 2, kNoFolder = 3, kDenied = 5, kBadHandle = 6, kFault = 31, kNoEntries = 18, kFull = 112, kNoSeek = 131, kExists = 183 };
Folders g_folders;
CommitCheck g_commit_check = nullptr;
std::function<void(const std::string&)> g_problem;
uint32_t g_error = 0;

bool fail(uint32_t error) { g_error = error; return false; }
uint32_t number_of(int error) {
    switch (error) {
    case ENOENT: return kNotFound;
    case ENOTDIR: return kNoFolder;
    case EACCES: case EPERM: case EROFS: return kDenied;
    case EEXIST: return 80;
    case ENOSPC: return kFull;
    default: return kFault;
    }
}
bool starts_with(std::string_view s, std::string_view head) { return s.size() >= head.size() && strncasecmp(s.data(), head.data(), head.size()) == 0; }

// Name of the game to a path below the game's folder, in UTF-8 and without "..". None when it lies on another drive or above the folder.
std::optional<std::string> inside(std::string_view name) {
    if (name.empty()) return std::nullopt;
    if (name.size() >= 2 && name[1] == ':' && lower(name[0]) == 'd') name.remove_prefix(std::min<size_t>(name.size(), 3)); // the disc shows the same files
    else if (name.size() > kSystemFolder.size() && starts_with(name, kSystemFolder)) name.remove_prefix(kSystemFolder.size() + 1); // settings without a folder
    else if (name.size() >= 2 && name[1] == ':') {
        if (!starts_with(name, kProgramFolder)) return std::nullopt;
        name.remove_prefix(kProgramFolder.size());
        if (!name.empty() && name[0] != '\\' && name[0] != '/') return std::nullopt;
    } else if (name[0] == '\\' || name[0] == '/') return std::nullopt;

    std::vector<std::string_view> parts;
    for (size_t i = 0; i <= name.size();) {
        const size_t end = std::min(name.find_first_of("\\/", i), name.size());
        const auto part = name.substr(i, end - i);
        i = end + 1;
        if (part.empty() || part == ".") continue;
        if (part != "..") parts.push_back(part);
        else if (parts.empty()) return std::nullopt;
        else parts.pop_back();
    }
    std::string path;
    for (const auto part : parts) { if (!path.empty()) path += '\\'; path += to_utf8(part); }
    return path;
}
std::optional<fs::path> existing(const std::string& path) {
    if (auto p = resolve_nocase(g_folders.saves, path)) return p;
    return resolve_nocase(g_folders.game, path);
}
// In the save folder. Creates the folders above it when the installation has them.
std::optional<fs::path> writable(const std::string& path) {
    if (auto p = resolve_nocase(g_folders.saves, path, true)) return p;
    const auto cut = path.rfind('\\');
    if (cut == path.npos) return std::nullopt;
    const std::string parent = path.substr(0, cut);
    const auto real = existing(parent);
    if (!real || !fs::is_directory(*real)) return std::nullopt;
    // One level at a time: a level that exists under another spelling must not get a second folder.
    for (size_t end = parent.find('\\');; end = parent.find('\\', end + 1)) {
        std::error_code ec;
        if (const auto level = resolve_nocase(g_folders.saves, parent.substr(0, end), true)) fs::create_directory(*level, ec);
        if (end == parent.npos) break;
    }
    return resolve_nocase(g_folders.saves, path, true);
}

// ---- saves: the old generation must survive an interrupted write ------------------------------------------
fs::path partial_name(const fs::path& target) { return target.parent_path() / ("." + target.filename().string() + ".tmp"); }
fs::path backup_name(const fs::path& target) { return target.string() + ".bak"; }
std::optional<fs::path> find_backup(const fs::path& target) { return resolve_nocase(target.parent_path(), target.filename().string() + ".bak"); } // the game spells the same save in two ways
bool is_players(const std::string& path) { return strcasecmp(path.c_str(), "Profiles") == 0; }
bool is_save(const std::string& path) { return (path.size() > 5 && starts_with(path, "save\\")) || is_players(path); }
bool restore_backup(const fs::path& target) {
    std::error_code ec;
    if (fs::exists(target, ec)) return false;
    const auto backup = find_backup(target);
    if (!backup) return false;
    fs::rename(*backup, target, ec);
    return !ec;
}
void keep_as_backup(const fs::path& target) {     // the link keeps the old file in place until the new one takes its name
    const fs::path backup = backup_name(target);
    std::error_code ec;
    if (!fs::exists(target, ec)) return;
    fs::remove(backup, ec);
    fs::create_hard_link(target, backup, ec);
    if (ec) fs::copy_file(target, backup, fs::copy_options::overwrite_existing, ec); // no links on FAT
    if (ec) log::warn(log::Cat::Filesystem, "no backup of {}: {}", target.string(), ec.message());
}
} // namespace

void set_folders(Folders folders) { g_folders = std::move(folders); }
void set_commit_check(CommitCheck check) { g_commit_check = check; }
void set_problem_handler(std::function<void(const std::string&)> handler) { g_problem = std::move(handler); }
void tell_player(const std::string& text) { if (g_problem) g_problem(text); }
uint32_t file_error() { return g_error; }

fs::path host_path(std::string_view name, bool for_write) {
    const auto path = inside(name);
    const auto real = !path ? std::nullopt : for_write ? writable(*path) : existing(*path);
    return real.value_or(fs::path{});
}

std::unique_ptr<DriveFile> DriveFile::open(std::string_view name, Access access, bool create) {
    std::unique_ptr<DriveFile> file(new DriveFile);
    const auto path = inside(name);
    if (!path) {
        fail(kNoFolder);
        if (name.empty() || access != Access::Write) return nullptr;
        file->fd_ = ::open("/dev/null", O_WRONLY | O_CLOEXEC); // output outside the game's folder is swallowed
        return file;
    }
    const auto real = existing(*path);
    if (real && fs::is_directory(*real)) { fail(kDenied); return nullptr; }
    if (!real && !create) { fail(kNotFound); log::debug(log::Cat::Filesystem, "not found: {}", *path); return nullptr; }
    if (std::string why; real && access == Access::Read && !create && is_save(*path) && !is_players(*path) && g_commit_check && !g_commit_check(*path, *real, why)) {
        fail(kDenied);                            // the game trusts what it reads: a text that is too long would overwrite its memory
        log::warn(log::Cat::Filesystem, "{} is not used: {}", real->string(), why);
        return nullptr;
    }
    int flags = O_CLOEXEC | (access == Access::Read ? O_RDONLY : access == Access::Write ? O_WRONLY : O_RDWR);
    fs::path opened;
    if (access == Access::Read && !create) opened = *real;
    else {
        const auto target = writable(*path);
        if (!target) { fail(kNoFolder); return nullptr; }
        std::error_code ec;
        if (real && *real != *target && !create) fs::copy_file(*real, *target, ec); // from the installation
        opened = *target;
        if (is_save(*path) && create) opened = partial_name(file->target_ = *target);
        else if (is_players(*path)) {             // the game changes this file in place (Hooligans.exe 0x41f9e0): work on a copy
            opened = partial_name(file->target_ = *target);
            fs::copy_file(*target, opened, fs::copy_options::overwrite_existing, ec);
            if (ec) { file->target_.clear(); fail(number_of(ec.value())); return nullptr; }
        }
        if (create) flags |= O_CREAT | O_TRUNC;
    }
    file->fd_ = ::open(opened.c_str(), flags, 0644);
    if (file->fd_ < 0) {
        const int error = errno;
        file->target_.clear();
        fail(number_of(error));
        log::warn(log::Cat::Filesystem, "cannot open {}: {}", opened.string(), std::strerror(error));
        return nullptr;
    }
    file->name_ = *path;
    file->changed_ = create;
    log::debug(log::Cat::Filesystem, "open {} {}", access == Access::Read ? "r" : "rw", opened.string());
    return file;
}
DriveFile::~DriveFile() {
    if (!target_.empty()) commit();
    else if (fd_ >= 0) ::close(fd_);
}
int64_t DriveFile::read(void* to, uint32_t bytes) {
    uint32_t done = 0;
    while (done < bytes) {
        const ssize_t n = ::read(fd_, static_cast<char*>(to) + done, bytes - done);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) { fail(number_of(errno)); return -1; }
        if (!n) break;
        done += uint32_t(n);
    }
    return done;
}
int64_t DriveFile::write(const void* from, uint32_t bytes) {
    changed_ = true;
    uint32_t done = 0;
    while (done < bytes) {
        const ssize_t n = ::write(fd_, static_cast<const char*>(from) + done, bytes - done);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) {
            fail(number_of(errno));
            failed_ = true;
            log::error(log::Cat::Filesystem, "write {}: {}", name_, std::strerror(errno));
            return -1;
        }
        done += uint32_t(n);
    }
    return done;
}
int64_t DriveFile::seek(int64_t to, int origin) {
    const int64_t at = ::lseek(fd_, to, origin);
    if (at < 0) fail(kNoSeek);
    return at;
}
bool DriveFile::truncate() { changed_ = true; return ::ftruncate(fd_, ::lseek(fd_, 0, SEEK_CUR)) == 0; }
bool DriveFile::sync() { return ::fdatasync(fd_) == 0; }

void DriveFile::commit() {
    const fs::path partial = partial_name(target_);
    std::error_code ec;
    if (!changed_) { ::close(fd_); fs::remove(partial, ec); return; }
    std::string why = failed_ ? "writing failed" : "";
    if (::fsync(fd_) != 0 && why.empty()) why = std::strerror(errno);
    if (::close(fd_) != 0 && why.empty()) why = std::strerror(errno);
    // At the first start the game creates an empty list of players and fills it later: there is no older one to protect.
    const bool first = is_players(name_) && (!fs::exists(target_, ec) || fs::file_size(target_, ec) == 0) && !find_backup(target_);
    if (why.empty() && g_commit_check && !first && !g_commit_check(name_, partial, why) && why.empty()) why = "the new file is damaged";
    if (why.empty()) {
        keep_as_backup(target_);
        fs::rename(partial, target_, ec);
        if (ec) why = ec.message();
    }
    if (!why.empty()) {
        fs::remove(partial, ec);
        restore_backup(target_);                  // the game deletes a save before it writes the new one (Hooligans.exe 0x404090)
        log::error(log::Cat::Filesystem, "{} was not saved: {}", target_.string(), why);
        tell_player("The file could not be saved: " + target_.filename().string() + "\n" + why + "\nThe previous version was kept.");
        return;
    }
    if (const int d = ::open(target_.parent_path().c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC); d >= 0) { ::fsync(d); ::close(d); }
    log::info(log::Cat::Filesystem, "saved {}", target_.string());
}

bool remove_file(std::string_view name) {
    const auto path = inside(name);
    if (!path) return fail(kNoFolder);
    const auto real = resolve_nocase(g_folders.saves, *path);
    if (!real) return fail(existing(*path) ? kDenied : kNotFound);
    const bool good = is_save(*path) ? ::rename(real->c_str(), backup_name(*real).c_str()) == 0 : ::unlink(real->c_str()) == 0;
    return good || fail(number_of(errno));
}
bool rename_file(std::string_view from, std::string_view to) {
    const auto a = inside(from), b = inside(to);
    if (!a || !b) return fail(kNoFolder);
    const auto source = resolve_nocase(g_folders.saves, *a);
    if (!source) return fail(existing(*a) ? kDenied : kNotFound);
    if (existing(*b)) return fail(kExists);
    const auto target = writable(*b);
    if (!target) return fail(kNoFolder);
    return ::rename(source->c_str(), target->c_str()) == 0 || fail(number_of(errno));
}
std::vector<std::string> list_folder(std::string_view pattern) {
    const auto path = inside(pattern);
    if (!path) { fail(kNoFolder); return {}; }
    const auto cut = path->rfind('\\');
    const std::string folder = cut == path->npos ? "" : path->substr(0, cut);
    std::string mask = cut == path->npos ? *path : path->substr(cut + 1);
    if (mask == "*.*") mask = "*";                // also names without a dot
    const bool is_save_folder = strcasecmp(folder.c_str(), "save") == 0; // the game takes every file there for a save, but the older generations are ours
    struct Less { bool operator()(const std::string& a, const std::string& b) const { return strcasecmp(a.c_str(), b.c_str()) < 0; } };
    std::set<std::string, Less> found;      // in the order of NTFS
    for (const auto& root : {g_folders.saves, g_folders.game}) {
        const auto real = resolve_nocase(root, folder);
        if (!real) continue;
        std::error_code ec;
        for (fs::directory_iterator it(*real, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string name = to_cp1252(it->path().filename().string());
            if (is_save_folder && (name.starts_with('.') || name.size() < 4 || strcasecmp(name.c_str() + name.size() - 4, ".x13") != 0)) continue;
            if (fnmatch(to_cp1252(mask).c_str(), name.c_str(), FNM_CASEFOLD | FNM_NOESCAPE) == 0) found.insert(name);
        }
        if (mask == "*" && !folder.empty()) found.insert({".", ".."});
    }
    if (found.empty()) fail(kNotFound);
    return {found.begin(), found.end()};
}
void remove_partial_saves() {
    std::error_code ec;
    const auto clean = [&](const fs::path& folder) {
        std::vector<fs::path> partial;
        for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string name = it->path().filename().string();
            if (name.size() > 5 && name.starts_with('.') && name.ends_with(".tmp")) partial.push_back(it->path());
        }
        for (const auto& file : partial) {
            const std::string name = file.filename().string();
            const fs::path target = folder / name.substr(1, name.size() - 5);
            log::warn(log::Cat::Filesystem, "removing unfinished {}", file.string());
            fs::remove(file, ec);
            // The unfinished file proves that writing was interrupted, so a missing target was not removed by the player.
            if (restore_backup(target)) log::warn(log::Cat::Filesystem, "restored the previous {}", target.string());
        }
    };
    clean(g_folders.saves);
    if (const auto save = resolve_nocase(g_folders.saves, "save")) clean(*save);
}
} // namespace hgn::platform
