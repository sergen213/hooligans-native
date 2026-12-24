#include "installer/internal.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <openssl/evp.h>
#include <stdexcept>
#include <sys/statvfs.h>
#include <unistd.h>

namespace hgn::installer::detail {
std::function<uint64_t(const fs::path&)> free_bytes_override;

std::string ascii_lower(std::string_view s) {
    std::string out(s);
    for (char& c : out)
        if (c >= 'A' && c <= 'Z') c = char(c + 32);
    return out;
}

bool valid_utf8(std::string_view s) {
    for (size_t i = 0; i < s.size();) {
        const auto c = uint8_t(s[i]);
        const int n = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
        if (n == 0 || i + size_t(n) > s.size()) return false;
        for (int k = 1; k < n; ++k)
            if ((uint8_t(s[i + size_t(k)]) & 0xC0) != 0x80) return false;
        if (n > 2) {
            const auto d = uint8_t(s[i + 1]);
            if ((c == 0xE0 && d < 0xA0) || (c == 0xED && d >= 0xA0) || (c == 0xF0 && d < 0x90) || (c == 0xF4 && d >= 0x90)) return false;
        }
        i += size_t(n);
    }
    return true;
}

namespace {
template <class F> bool all_components(std::string_view p, F&& ok) {
    for (size_t i = 0; i <= p.size();) {
        const size_t e = std::min(p.find_first_of("/\\", i), p.size());
        if (!ok(p.substr(i, e - i))) return false;
        i = e + 1;
    }
    return true;
}
} // namespace

bool has_traversal(std::string_view p) {
    if (!p.empty() && (p[0] == '/' || p[0] == '\\')) return true;
    if (p.size() > 1 && p[1] == ':') return true;
    return !all_components(p, [](std::string_view c) { return c != ".."; });
}

bool is_safe_relative(std::string_view p) {
    if (p.empty() || p.size() > 1024 || has_traversal(p) || !valid_utf8(p)) return false;
    for (const char c : p)
        if (uint8_t(c) < 0x20 || c == 0x7F || c == '\\' || c == ':') return false;
    return all_components(p, [](std::string_view c) { return !c.empty() && c != "." && c.size() <= 255; });
}

std::string latin1_to_utf8(std::string_view s) {
    std::string out;
    for (const char ch : s) {
        const auto c = uint8_t(ch);
        if (c < 0x80) out += ch;
        else { out += char(0xC0 | c >> 6); out += char(0x80 | (c & 63)); }
    }
    return out;
}

Hasher::Hasher(Digest digest) : context_(EVP_MD_CTX_new()) {
    if (!context_ || EVP_DigestInit_ex(static_cast<EVP_MD_CTX*>(context_), digest == Digest::Md5 ? EVP_md5() : EVP_sha256(), nullptr) != 1) {
        EVP_MD_CTX_free(static_cast<EVP_MD_CTX*>(context_));
        throw std::runtime_error("The system's OpenSSL refuses to compute checksums.");
    }
}
Hasher::~Hasher() { EVP_MD_CTX_free(static_cast<EVP_MD_CTX*>(context_)); }
void Hasher::add(std::span<const uint8_t> data) { EVP_DigestUpdate(static_cast<EVP_MD_CTX*>(context_), data.data(), data.size()); }
std::string Hasher::hex() {
    unsigned char raw[EVP_MAX_MD_SIZE];
    unsigned n = 0;
    EVP_DigestFinal_ex(static_cast<EVP_MD_CTX*>(context_), raw, &n);
    std::string hex(size_t(n) * 2, '0');
    for (unsigned i = 0; i < n; ++i) {
        hex[i * 2] = "0123456789abcdef"[raw[i] >> 4];
        hex[i * 2 + 1] = "0123456789abcdef"[raw[i] & 15];
    }
    return hex;
}

std::string sha256_text(std::string_view s) {
    Hasher h;
    h.add({reinterpret_cast<const uint8_t*>(s.data()), s.size()});
    return h.hex();
}

std::optional<FileHash> hash_file(const fs::path& path, const std::atomic<bool>* cancel, const BytesFn& on_bytes, bool sync) {
    constexpr size_t kBlock = 1u << 20;
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return std::nullopt;
    ::posix_fadvise(fd, 0, 0, POSIX_FADV_SEQUENTIAL);
    const auto buffer = std::make_unique_for_overwrite<uint8_t[]>(kBlock);
    Hasher hasher;
    FileHash out;
    int error = 0;
    for (;;) {
        if (cancel && *cancel) { error = ECANCELED; break; }
        const ssize_t n = ::read(fd, buffer.get(), kBlock);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) error = errno;
        if (n <= 0) break;
        hasher.add({buffer.get(), size_t(n)});
        out.size += uint64_t(n);
        if (on_bytes) on_bytes(uint64_t(n));
    }
    if (!error && sync && ::fsync(fd) != 0) error = errno;
    ::close(fd);
    if (error) { errno = error; return std::nullopt; }
    out.digest = hasher.hex();
    return out;
}

void write_new_file(const fs::path& to, const std::function<void(const Sink&)>& body) {
    const auto failed = [&] {
        const int error = errno;
        return Failure(error == ENOSPC || error == EDQUOT ? Error::NoSpace : Error::Io, error == ENOSPC || error == EDQUOT ? "The disk is full." : std::format("\"{}\" cannot be written: {}.", to.string(), std::strerror(error)));
    };
    std::error_code ec;
    fs::create_directories(to.parent_path(), ec);
    const int fd = ::open(to.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (fd < 0) throw failed();
    try {
        body([&](std::span<const uint8_t> data) {
            while (!data.empty()) {
                const ssize_t n = ::write(fd, data.data(), data.size());
                if (n < 0 && errno == EINTR) continue;
                if (n < 0) throw failed();
                data = data.subspan(size_t(n));
            }
        });
    } catch (...) {
        ::close(fd);
        ::unlink(to.c_str());
        throw;
    }
    if (::close(fd) != 0) { const Failure f = failed(); ::unlink(to.c_str()); throw f; }
}

uint64_t free_bytes(const fs::path& path) {
    std::error_code ec;
    fs::path p = fs::absolute(path, ec);
    while (!fs::exists(p, ec) && p.has_relative_path()) p = p.parent_path();
    if (free_bytes_override) return free_bytes_override(p);
    struct statvfs st{};
    return ::statvfs(p.c_str(), &st) == 0 ? uint64_t(st.f_bavail) * st.f_frsize : 0;
}

std::string iso_time() {
    return std::format("{:%FT%TZ}", std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()));
}
} // namespace hgn::installer::detail
