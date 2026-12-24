// InstallShield cabinets, versions 6 and later: data1.hdr describes every file of the setup, dataN.cab hold the packed
// ones. The format is known from the unshield project (MIT, David Eriksson). Every offset comes from an untrusted file
// and is checked here.
#include "installer/internal.h"
#include <algorithm>
#include <cstring>
#include <zlib.h>

namespace hgn::installer::detail {
namespace {
constexpr uint32_t kSignature = 0x28635349;
constexpr size_t kDescriptor = 0x57, kCommonHeader = 20, kVolumeHeader = 64, kGroupLists = 71;
constexpr uint16_t kSplit = 1, kObfuscated = 2, kCompressed = 4, kInvalid = 8;

[[noreturn]] void damaged(std::string_view what) { throw Failure(Error::InvalidData, std::format("The setup files are damaged: {}.", what)); }

class Bytes {
public:
    explicit Bytes(std::span<const uint8_t> d) : d_(d) {}
    template <class T> T get(uint64_t at) const {
        if (at > d_.size() || sizeof(T) > d_.size() - at) damaged("data1.hdr is incomplete");
        T v = 0;
        for (size_t i = 0; i < sizeof(T); ++i) v = T(v | T(d_[size_t(at) + i]) << (8 * i));
        return v;
    }
    std::string text(uint64_t at) const {
        const auto rest = at < d_.size() ? d_.subspan(size_t(at)) : std::span<const uint8_t>();
        const auto end = std::ranges::find(rest, 0);
        if (end == rest.end() || end - rest.begin() > 1024) damaged("data1.hdr has an invalid name");
        const std::string s(rest.begin(), end);
        return valid_utf8(s) ? s : latin1_to_utf8(s);
    }
    std::string hex(uint64_t at, size_t n) const {
        std::string out;
        bool any = false;
        for (size_t i = 0; i < n; ++i) { const auto b = get<uint8_t>(at + i); any |= b != 0; out += std::format("{:02x}", b); }
        return any ? out : std::string();
    }
private:
    std::span<const uint8_t> d_;
};

std::string join(std::string a, std::string b) {
    std::ranges::replace(a, '\\', '/');
    std::ranges::replace(b, '\\', '/');
    while (a.starts_with('/')) a.erase(0, 1);
    while (a.ends_with('/')) a.pop_back();
    return a.empty() ? b : b.empty() ? a : a + "/" + b;
}
} // namespace

Cabinet::Cabinet(std::span<const uint8_t> header, Volumes volumes) : volumes_(std::move(volumes)) {
    const Bytes d(header);
    if (d.get<uint32_t>(0) != kSignature) damaged("data1.hdr is not an InstallShield header");
    const uint32_t version = d.get<uint32_t>(4), major = version >> 24 == 1 ? version >> 12 & 15 : version >> 24 == 2 || version >> 24 == 4 ? (version & 0xffff) / 100 : 0;
    if (major < 6 || major >= 17) throw Failure(Error::UnknownMedia, "This setup was made with an InstallShield version that is not supported.");
    const uint64_t base = d.get<uint32_t>(12), table = base + d.get<uint32_t>(base + 0x0c), second = table + d.get<uint32_t>(base + 0x2c);
    const uint32_t directories = d.get<uint32_t>(base + 0x1c), count = d.get<uint32_t>(base + 0x28);
    if (count > kMaxEntries || directories > kMaxEntries) damaged("data1.hdr lists far too many files");
    const auto directory = [&](uint32_t i) { if (i >= directories) damaged("a file has no folder"); return d.text(table + d.get<uint32_t>(table + 4ull * i)); };

    // Component scripts decide what gets installed; here the full installation is wanted, which is every group that
    // goes to the game folder. Setup's own groups have names in angle brackets.
    size_t groups = 0;
    uint64_t total = 0;
    for (size_t list = 0; list < kGroupLists; ++list)
        for (uint32_t node = d.get<uint32_t>(base + 0x3e + 4 * list); node != 0; node = d.get<uint32_t>(base + node + 8)) {
            if (++groups > 1000) damaged("data1.hdr has an endless list");
            const std::string name = d.text(base + d.get<uint32_t>(base + node));
            const uint64_t group = base + d.get<uint32_t>(base + node + 4);
            const uint32_t first = d.get<uint32_t>(group + 0x16), last = d.get<uint32_t>(group + 0x1a);
            if (name.starts_with('<') || first == 0xffffffff || last == 0xffffffff) continue;
            const auto optional_text = [&](uint64_t at) { const uint32_t o = d.get<uint32_t>(at); return o ? d.text(base + o) : std::string(); };
            const std::string source = optional_text(group + 0x1e);
            std::string target = optional_text(group + 0x3a);
            constexpr std::string_view kTarget = "<TARGETDIR>", kWindows = "<WINDIR>";
            // Setup puts the settings into the Windows folder: one variant plays films from the disc, the "full" one from
            // the game folder. We have the films there, and keep the file with the game.
            if (target.starts_with(kTarget)) target.erase(0, kTarget.size());
            else if (target == kWindows && ascii_lower(name).ends_with("full")) target.clear();
            else continue;
            if (last < first || last >= count) damaged("a file group is out of range");
            for (uint32_t i = first; i <= last; ++i) {
                uint32_t index = i;
                uint64_t at = second + uint64_t(index) * kDescriptor;
                const auto flags = d.get<uint16_t>(at);
                const uint32_t name_at = d.get<uint32_t>(at + 0x3a);
                if (flags & kInvalid || name_at == 0) continue;
                const std::string file = d.text(table + name_at), folder = directory(d.get<uint16_t>(at + 0x3e));
                CabinetFile f;
                f.path = join(target, join(folder, file));
                if (!is_safe_relative(f.path)) damaged("a file name is unsafe");
                // Equal files are stored once and linked.
                for (uint32_t steps = 0; d.get<uint8_t>(at + 0x54) & 1; ++steps) {
                    index = d.get<uint32_t>(at + 0x4c);
                    if (index >= count || steps > count) damaged("a file link is out of range");
                    at = second + uint64_t(index) * kDescriptor;
                }
                f.flags = d.get<uint16_t>(at);
                f.size = d.get<uint64_t>(at + 2);
                f.packed = d.get<uint64_t>(at + 10);
                f.at = d.get<uint64_t>(at + 18);
                f.md5 = d.hex(at + 26, 16);
                f.volume = d.get<uint16_t>(at + 0x55);
                f.index = index;
                if (f.size > kMaxFile || (total += f.size) > kMaxTotal) damaged("the listed files are far too large");
                if (f.at == 0) {
                    f.outside = join(source, join(folder, file));
                    if (!is_safe_relative(f.outside)) damaged("a file name is unsafe");
                }
                files_.push_back(std::move(f));
            }
        }
    if (files_.empty()) damaged("data1.hdr lists no files for the game folder");
}

void Cabinet::extract(const CabinetFile& f, const Sink& sink, const Context& context) const {
    Source volume;
    int number = f.volume;
    uint64_t at = 0, left = 0;
    unsigned seed = 0;
    const auto open_volume = [&] {
        volume = volumes_(number);
        if (!volume) throw Failure(Error::MissingCompanion, std::format("data{}.cab is missing next to data1.hdr.", number));
        uint8_t raw[kCommonHeader + kVolumeHeader];
        volume->read(0, raw, sizeof raw);
        const Bytes h(raw);
        if (h.get<uint32_t>(0) != kSignature) damaged(std::format("data{}.cab is not an InstallShield cabinet", number));
        const uint64_t whole = f.flags & kCompressed ? f.packed : f.size;
        at = f.at;
        left = whole;
        if (f.flags & kSplit) {
            // A split file is the last one of its volume or the first one of the next; the volume header has its parts.
            const bool last = f.index == h.get<uint32_t>(kCommonHeader + 12) && h.get<uint64_t>(kCommonHeader + 40) != 0x7fffffff, first = f.index == h.get<uint32_t>(kCommonHeader + 8);
            if (!last && !first) damaged(std::format("a part of \"{}\" is missing", f.path));
            const uint64_t part = kCommonHeader + (last ? 40 : 16);
            at = h.get<uint64_t>(part);
            left = h.get<uint64_t>(part + (f.flags & kCompressed ? 16 : 8));
        }
        if (at > volume->size() || left > volume->size() - at) damaged(std::format("data{}.cab is incomplete", number));
    };
    const auto read = [&](uint8_t* to, size_t n) {
        uint8_t* const begin = to;
        const size_t all = n;
        while (n > 0) {
            if (left == 0) {
                if (!(f.flags & kSplit) || ++number > 100) damaged(std::format("\"{}\" ends too early", f.path));
                open_volume();
                if (left == 0) damaged(std::format("a part of \"{}\" is missing", f.path));
            }
            const size_t step = size_t(std::min<uint64_t>(n, left));
            volume->read(at, to, step);
            to += step; at += step; left -= step; n -= step;
        }
        if (f.flags & kObfuscated)
            for (size_t i = 0; i < all; ++i, ++seed) {
                const uint8_t x = begin[i] ^ 0xd5;
                begin[i] = uint8_t((x >> 2 | x << 6) - seed % 0x47);
            }
    };

    open_volume();
    Hasher md5(Digest::Md5);
    uint64_t written = 0;
    const auto deliver = [&](std::span<const uint8_t> data) {
        written += data.size();
        if (written > f.size) damaged(std::format("\"{}\" is larger than listed", f.path));
        md5.add(data);
        sink(data);
    };
    std::vector<uint8_t> in(0x10000), out(0x10001); // one spare byte lets inflate read past a full 64 KiB block to its end mark
    for (uint64_t rest = f.flags & kCompressed ? f.packed : f.size; rest > 0;) {
        context.check();
        if (!(f.flags & kCompressed)) {
            const size_t n = size_t(std::min<uint64_t>(rest, out.size()));
            read(out.data(), n);
            deliver({out.data(), n});
            rest -= n;
            continue;
        }
        uint8_t prefix[2];
        read(prefix, 2);
        const size_t n = size_t(prefix[0] | prefix[1] << 8);
        if (n == 0 || n + 2 > rest) damaged(std::format("\"{}\" cannot be unpacked", f.path));
        read(in.data(), n);
        rest -= n + 2;
        z_stream z{};
        if (::inflateInit2(&z, -MAX_WBITS) != Z_OK) throw Failure(Error::ExtractFailed, "Not enough memory to unpack the setup files.");
        z.next_in = in.data();
        z.avail_in = uInt(n);
        z.next_out = out.data();
        z.avail_out = uInt(out.size());
        const int status = ::inflate(&z, Z_SYNC_FLUSH);
        const size_t got = out.size() - z.avail_out;
        const bool done = (status == Z_STREAM_END || status == Z_OK) && z.avail_in == 0;
        ::inflateEnd(&z);
        if (!done || got == 0) damaged(std::format("\"{}\" cannot be unpacked", f.path));
        deliver({out.data(), got});
    }
    if (written != f.size) damaged(std::format("\"{}\" is shorter than listed", f.path));
    if (const std::string have = md5.hex(); !f.md5.empty() && have != f.md5) damaged(std::format("the checksum of \"{}\" is wrong", f.path));
}
} // namespace hgn::installer::detail
