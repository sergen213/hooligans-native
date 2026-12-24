// ZIP, 7z and RAR through libarchive. Only plain files come out, below a directory of ours, and never more than listed.
#include "installer/internal.h"
#include <algorithm>
#include <archive.h>
#include <archive_entry.h>
#include <cerrno>
#include <clocale>
#include <cstring>
#include <set>

namespace hgn::installer::detail {
namespace {
// libarchive converts names to the character set of the thread's locale and drops those that do not fit.
class Utf8Locale {
public:
    Utf8Locale() : locale_(::newlocale(LC_CTYPE_MASK, "C.UTF-8", nullptr)), old_(locale_ ? ::uselocale(locale_) : locale_t{}) {}
    ~Utf8Locale() { if (locale_) { ::uselocale(old_); ::freelocale(locale_); } }
    Utf8Locale(const Utf8Locale&) = delete;
    Utf8Locale& operator=(const Utf8Locale&) = delete;
private:
    locale_t locale_, old_;
};

class Reader {
public:
    Reader(const fs::path& path, const Context& context) : path_(path), context_(context), archive_(::archive_read_new()) {
        if (!archive_) throw Failure(Error::Io, "Not enough memory to read the archive.");
        ::archive_read_support_filter_all(archive_);
        ::archive_read_support_format_zip(archive_);
        ::archive_read_support_format_7zip(archive_);
        ::archive_read_support_format_rar(archive_);
        ::archive_read_support_format_rar5(archive_);
        ::archive_read_support_format_tar(archive_);
        if (::archive_read_open_filename(archive_, path.c_str(), 1u << 18) != ARCHIVE_OK) {
            const Failure f(Error::UnknownMedia, std::format("\"{}\" is not a readable archive.", path.filename().string()));
            ::archive_read_free(archive_);
            throw f;
        }
    }
    ~Reader() { ::archive_read_free(archive_); }
    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;

    // The next plain file; its name is checked. Links and devices have no business in a game archive and are skipped.
    std::optional<Member> next() {
        for (;;) {
            context_.check();
            const int status = ::archive_read_next_header(archive_, &entry_);
            if (status == ARCHIVE_EOF) return std::nullopt;
            if (status < ARCHIVE_WARN) damaged();
            if (++entries_ > kMaxEntries) throw Failure(Error::InvalidData, "The archive has far too many files.");
            if (::archive_entry_filetype(entry_) != AE_IFREG || ::archive_entry_hardlink(entry_)) continue;
            if (::archive_entry_is_data_encrypted(entry_) == 1) throw Failure(Error::InvalidData, "The archive is protected with a password. Unpack it first and choose the folder.");
            const char* raw = ::archive_entry_pathname_utf8(entry_);
            if (!raw) raw = ::archive_entry_pathname(entry_);
            std::string name = raw ? raw : "";
            if (!valid_utf8(name)) name = latin1_to_utf8(name);
            std::ranges::replace(name, '\\', '/');
            while (name.starts_with("./")) name.erase(0, 2);
            if (!is_safe_relative(name)) throw Failure(Error::InvalidData, "Refusing this archive: it contains an unsafe file name.");
            if (name.starts_with("__MACOSX/") || name.substr(name.rfind('/') + 1).starts_with("._")) continue;
            return Member{std::move(name), ::archive_entry_size_is_set(entry_) ? uint64_t(std::max<int64_t>(0, ::archive_entry_size(entry_))) : 0};
        }
    }
    // The content of the current file. Returns false from the sink to stop early.
    void content(const std::function<bool(std::span<const uint8_t>)>& sink) {
        for (;;) {
            context_.check();
            const ssize_t n = ::archive_read_data(archive_, buffer_.data(), buffer_.size());
            if (n < 0) damaged();
            if (n == 0 || !sink({buffer_.data(), size_t(n)})) return;
        }
    }
private:
    [[noreturn]] void damaged() {
        const char* text = ::archive_error_string(archive_);
        const std::string reason = text ? text : "unknown error";
        if (ascii_lower(reason).contains("multi")) throw Failure(Error::MissingCompanion, "This archive has several parts, which cannot be read directly. Unpack it first and choose the folder.");
        throw Failure(Error::InvalidData, std::format("The archive \"{}\" is damaged or of an unsupported kind. ({})", path_.filename().string(), reason));
    }
    const Utf8Locale locale_;
    const fs::path& path_;
    const Context& context_;
    ::archive* archive_;
    ::archive_entry* entry_ = nullptr;
    size_t entries_ = 0;
    std::vector<uint8_t> buffer_ = std::vector<uint8_t>(1u << 20);
};
} // namespace

bool looks_like_archive(const fs::path& path) {
    try {
        const Source f = open_file(path);
        uint8_t m[8]{};
        f->read(0, m, size_t(std::min<uint64_t>(sizeof m, f->size())));
        const auto is = [&](std::string_view s) { return std::memcmp(m, s.data(), s.size()) == 0; };
        return is("PK\x03\x04") || is("PK\x05\x06") || is("7z\xBC\xAF\x27\x1C") || is("Rar!\x1A\x07") || is("\x1F\x8B") || is("\xFD" "7zXZ") || is("BZh") || is("\x28\xB5\x2F\xFD");
    } catch (const Failure&) {
        return false;
    }
}

std::vector<Member> list_archive(const fs::path& path, const Context& context) {
    Reader reader(path, context);
    std::vector<Member> out;
    while (auto m = reader.next()) out.push_back(std::move(*m));
    return out;
}

std::vector<uint8_t> read_member(const fs::path& path, const std::string& member, size_t limit, const Context& context) {
    Reader reader(path, context);
    std::vector<uint8_t> out;
    while (const auto m = reader.next()) {
        if (m->path != member) continue;
        reader.content([&](std::span<const uint8_t> data) {
            out.insert(out.end(), data.begin(), data.begin() + std::ptrdiff_t(std::min(data.size(), limit - out.size())));
            return out.size() < limit;
        });
        break;
    }
    return out;
}

void unpack_members(const fs::path& path, const std::vector<Member>& members, const fs::path& to, const Context& context) {
    std::map<std::string, uint64_t> wanted; // name -> listed size
    uint64_t total = 0, done = 0;
    for (const auto& m : members) { wanted[m.path] = m.size; total += m.size; }
    if (total > kMaxTotal) throw Failure(Error::InvalidData, "The archive is far larger than the game.");
    Reader reader(path, context);
    std::set<std::string> written; // two names that differ only in case would hide one another later
    while (written.size() < wanted.size()) {
        const auto m = reader.next();
        if (!m) break;
        const auto it = wanted.find(m->path);
        if (it == wanted.end()) continue;
        if (!written.insert(ascii_lower(m->path)).second) throw Failure(Error::InvalidData, std::format("Refusing this archive: \"{}\" is in it twice.", m->path));
        uint64_t size = 0;
        // Formats without a size in the listing stay below the general bound.
        const uint64_t limit = it->second ? it->second : kMaxFile;
        write_new_file(to / m->path, [&](const Sink& sink) {
            reader.content([&](std::span<const uint8_t> data) {
                size += data.size();
                if (size > limit || (done += data.size()) > kMaxTotal) throw Failure(Error::InvalidData, std::format("Refusing this archive: \"{}\" is larger than it claims.", m->path));
                sink(data);
                context.report(Stage::Unpack, total ? std::min(1.0, double(done) / double(total)) : 0, m->path);
                return true;
            });
        });
        if (it->second && size != it->second) throw Failure(Error::InvalidData, std::format("The archive is damaged: \"{}\" is incomplete.", m->path));
    }
    if (written.size() < wanted.size()) throw Failure(Error::InvalidData, "The archive is damaged: files in its list are missing.");
}
} // namespace hgn::installer::detail
