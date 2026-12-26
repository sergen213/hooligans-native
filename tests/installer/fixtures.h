#pragma once
// A small synthetic game and writers for the media it can come on. Nothing here is taken from the real game.
#include <archive.h>
#include <archive_entry.h>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include <zlib.h>
#include "installer/internal.h"

namespace fixture {
namespace fs = std::filesystem;
using namespace hgn;
using namespace hgn::installer;
using Files = std::map<std::string, std::string>;

inline void put(const fs::path& p, std::string_view s) { fs::create_directories(p.parent_path()); std::ofstream(p, std::ios::binary) << s; }
inline std::string get(const fs::path& p) { std::ifstream in(p, std::ios::binary); return {std::istreambuf_iterator<char>(in), {}}; }
inline std::span<const uint8_t> bytes(std::string_view s) { return {reinterpret_cast<const uint8_t*>(s.data()), s.size()}; }

inline void word(std::string& out, uint64_t v, int n) { for (int i = 0; i < n; ++i) out += char(v >> (8 * i)); }
inline void patch(std::string& out, size_t at, uint64_t v, int n) { for (int i = 0; i < n; ++i) out[at + size_t(i)] = char(v >> (8 * i)); }

// Content that does not compress to nothing and differs for every seed.
inline std::string noise(size_t n, uint32_t seed) {
    std::string out(n, '\0');
    for (char& c : out) { seed = seed * 1664525 + 1013904223; c = char(seed >> 24 & 0x3f); }
    return out;
}

constexpr size_t kFrame = 2352;
inline std::string wav(const std::string& pcm) {
    std::string h = "RIFF";
    word(h, pcm.size() + 36, 4);
    h += "WAVEfmt ";
    word(h, 16, 4); word(h, 1, 2); word(h, 2, 2); word(h, 44100, 4); word(h, 176400, 4); word(h, 4, 2); word(h, 16, 2);
    h += "data";
    word(h, pcm.size(), 4);
    return h + pcm;
}

// Texts of our own at the places where the program of the USA disc has its own, and a program file that holds them.
inline image::PlayerWords program_words() {
    image::PlayerWords out;
    for (const auto& t : image::kHooligans.player_texts)
        for (const auto at : t.places) out[at] = image::room_for_text(image::kHooligans, at) < 8 ? "abc" : std::format("\xe4\\ {} ", out.size());
    return out;
}
inline const std::string& program_file() {
    static const std::string file = [] {
        constexpr uint32_t kStart = 0x529000, kEnd = 0x53d000, kAt = 0x400;
        std::string f(kAt, '\0');
        patch(f, 0x3c, 0x80, 4); patch(f, 0x80 + 6, 2, 2); patch(f, 0x80 + 20, 0xe0, 2);
        const size_t row = 0x80 + 24 + 0xe0;
        patch(f, row + 12, 0x1000, 4); patch(f, row + 16, 0x200, 4); patch(f, row + 20, 0x200, 4);
        patch(f, row + 52, kStart - 0x400000, 4); patch(f, row + 56, kEnd - kStart, 4); patch(f, row + 60, kAt, 4);
        f.append(kEnd - kStart, '\0');
        for (const auto& [at, text] : program_words()) f.replace(kAt + at - kStart, text.size(), text);
        return f;
    }();
    return file;
}
inline const std::string& texts_file() { static const std::string file = image::to_file(program_words()); return file; }

enum class Kind { Usa, Eu };
// What an installation holds, by path. Films differ between the editions like some of the real ones.
inline Files game(Kind k) {
    const bool usa = k == Kind::Usa;
    return {{"Hooligans.exe", usa ? program_file() : "synthetic protected program"}, {"XIIIGame.dll", usa ? "layer usa" : "layer eu"}, {"Logix.dll", "simulation"}, {"XIIIConnection.dll", "network"}, {"settings.exe", "tool"},
        {"hooligans.x13", noise(150'000, usa ? 1 : 2)}, {"resource.x13", noise(200'000, 3)}, {"level/level1.x13", noise(5'000, 4)}, {"level/level2.x13", noise(70'000, 5)}, {"MPlevel/MPlevel1.x13", noise(3'000, 6)},
        {"Logos/team00.bmp", noise(900, 7)}, {"Logos/team01.bmp", noise(900, usa ? 12 : 13)}, {"intro.m13", noise(90'000, 8)}, {"introlvl1.m13", noise(100'000, usa ? 9 : 10)}, {"settingsHelp.txt", "help"}, {"Manual/MANUAL.htm", "<html>manual</html>"}, {"Manual/Images/logo.gif", noise(400, 11)},
        {"XIIIHooligans.ini", "[Source]\r\nMovie=Program\r\n"}};
}
// What an import makes of it: no program files, and the texts of the USA program.
inline Files imported(Kind k) {
    Files out = game(k);
    for (const char* f : {"Hooligans.exe", "XIIIGame.dll", "Logix.dll", "XIIIConnection.dll", "settings.exe"}) out.erase(f);
    if (k == Kind::Usa) out[std::string(image::kTextsFile)] = texts_file();
    else out.erase("Manual/Images/logo.gif");
    return out;
}
// Raw samples of the audio tracks 2 and 3.
inline std::map<int, std::string> music(Kind k) { return {{2, noise(kFrame * 40, k == Kind::Usa ? 20 : 21)}, {3, noise(kFrame * 30, k == Kind::Usa ? 22 : 23)}}; }
inline const std::string kCracked = "synthetic cracked program";

// ---- InstallShield ---------------------------------------------------------------------------------------------
struct SetupFiles { std::string header, cab1, cab2; Files loose; };

// Films and manual lie loose on the disc, everything else in data1.cab and data2.cab. One file is split between them,
// one is obfuscated and one is stored, so that every way of packing occurs.
inline SetupFiles make_setup(const Files& files) {
    struct Group { std::string name, source, target; std::vector<std::string> paths; };
    std::vector<Group> groups{{"Program Files", "", "<TARGETDIR>", {}}, {"levels", "", "<TARGETDIR>\\level", {}}, {"MPlevels", "", "<TARGETDIR>\\MPlevel", {}}, {"logos", "", "<TARGETDIR>\\Logos", {}},
        {"Movie", "media", "<TARGETDIR>", {}}, {"Manual", "Manual", "<TARGETDIR>\\Manual", {}}, {"Ini files Full", "", "<WINDIR>", {}}, {"Ini files CD", "", "<WINDIR>", {}}, {"<Support>Script", "", "<SUPPORTDIR>", {}}};
    for (const auto& [path, content] : files) {
        const size_t g = path.starts_with("level/") ? 1 : path.starts_with("MPlevel/") ? 2 : path.starts_with("Logos/") ? 3 : path.ends_with(".m13") ? 4 : path.starts_with("Manual/") ? 5 : path.ends_with(".ini") ? 6 : 0;
        groups[g].paths.push_back(path);
    }
    const std::vector<std::string> folders{"", "Images"};
    SetupFiles out;
    std::string table(folders.size() * 4, '\0'), strings, descriptors;
    size_t count = 3; // the last ones are for the groups an import must leave alone
    for (const auto& g : groups) count += g.paths.size();
    const size_t second = table.size(), text_at = second + count * 0x57;
    const auto text = [&](const std::string& s) { const size_t at = text_at + strings.size(); strings += s + '\0'; return at; };
    for (size_t i = 0; i < folders.size(); ++i) patch(table, i * 4, text(folders[i]), 4);

    std::string volumes[2] = {std::string(84, '\0'), std::string(84, '\0')};
    for (auto& v : volumes) { patch(v, 0, 0x28635349, 4); patch(v, 4, 0x0100600c, 4); patch(v, 12, 0x200, 4); }
    struct Range { size_t first, last; };
    std::vector<Range> ranges;
    size_t index = 0;
    const auto add = [&](const std::string& path, const std::string& content, bool loose) {
        const size_t slash = path.rfind('/');
        const std::string name = path.substr(slash + 1);
        uint16_t flags = 0;
        std::string packed = content;
        size_t volume = path.ends_with(".x13") ? 1 : 0, at = 0;
        if (!loose) {
            const bool stored = path == "Logix.dll", hidden = path == "level/level2.x13";
            if (!stored) {
                flags |= 4;
                packed.clear();
                for (size_t i = 0; i < content.size(); i += 0x10000) {
                    const std::string part = content.substr(i, 0x10000);
                    std::string z(part.size() + 1000, '\0');
                    z_stream s{};
                    deflateInit2(&s, 9, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
                    s.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(part.data())); s.avail_in = uInt(part.size());
                    s.next_out = reinterpret_cast<Bytef*>(z.data()); s.avail_out = uInt(z.size());
                    deflate(&s, i == 0 ? Z_SYNC_FLUSH : Z_FINISH); // real cabinets have both endings
                    z.resize(z.size() - s.avail_out);
                    deflateEnd(&s);
                    word(packed, z.size(), 2);
                    packed += z;
                }
            }
            if (hidden) {
                flags |= 2;
                for (size_t i = 0; i < packed.size(); ++i) { const auto t = uint8_t(uint8_t(packed[i]) + i % 0x47); packed[i] = char(uint8_t(t << 2 | t >> 6) ^ 0xd5); }
            }
            if (path == "resource.x13") {
                flags |= 1;
                volume = 0;
                const size_t half = packed.size() / 2;
                const auto part = [&](std::string& v, size_t field, size_t index_field, const std::string& data) {
                    patch(v, 20 + index_field, index, 4); patch(v, 20 + field, v.size(), 8); patch(v, 28 + field, content.size() / 2, 8); patch(v, 36 + field, data.size(), 8);
                    v += data;
                };
                at = volumes[0].size();
                part(volumes[0], 40, 12, packed.substr(0, half));
                part(volumes[1], 16, 8, packed.substr(half));
            } else {
                at = volumes[volume].size();
                volumes[volume] += packed;
            }
        }
        detail::Hasher md5(detail::Digest::Md5);
        md5.add(bytes(content));
        const std::string hex = md5.hex();
        std::string d;
        word(d, flags, 2); word(d, content.size(), 8); word(d, packed.size(), 8); word(d, at, 8);
        for (size_t i = 0; i < 16; ++i) d += char(std::stoi(hex.substr(i * 2, 2), nullptr, 16));
        d += std::string(16, '\0');
        word(d, text(name), 4); word(d, path.starts_with("Manual/Images/") ? 1 : 0, 2);
        d += std::string(12, '\0');
        word(d, 0, 4); word(d, 0, 4); word(d, 0, 1); word(d, volume + 1, 2);
        descriptors += d;
        ++index;
    };
    for (const auto& g : groups) {
        const size_t first = index;
        for (const auto& p : g.paths) {
            const bool loose = !g.source.empty();
            add(p, files.at(p), loose);
            if (loose) out.loose[g.source == "media" ? "media/" + p : p] = files.at(p);
        }
        if (g.name == "Ini files CD") add("XIIIHooligans.ini", "[Source]\r\nMovie=CDROM\r\n", false);
        if (g.name.starts_with('<')) { add("setup.inx", "script", false); add("isrt.dll", "runtime", false); }
        ranges.push_back({first, index - 1});
    }
    table += descriptors + strings;

    // Descriptor: fixed fields, 71 group lists, 71 component lists, then what they point to.
    std::string body(0x276, '\0'), extra;
    const auto store = [&](const std::string& s) { const size_t at = body.size() + extra.size(); extra += s; return at; };
    size_t next = 0;
    for (size_t i = groups.size(); i-- > 0;) {
        std::string g(0x60, '\0');
        patch(g, 0x16, ranges[i].first, 4); patch(g, 0x1a, ranges[i].last, 4);
        if (!groups[i].source.empty()) patch(g, 0x1e, store(groups[i].source + '\0'), 4);
        patch(g, 0x3a, store(groups[i].target + '\0'), 4);
        const size_t at = store(g);
        std::string node;
        word(node, store(groups[i].name + '\0'), 4); word(node, at, 4); word(node, next, 4);
        next = store(node);
    }
    patch(body, 0x3e + 4 * 5, next, 4);
    body += extra;
    patch(body, 0x0c, body.size(), 4); patch(body, 0x1c, folders.size(), 4); patch(body, 0x28, count, 4); patch(body, 0x2c, second, 4);
    out.header = std::string(0x200, '\0');
    patch(out.header, 0, 0x28635349, 4); patch(out.header, 4, 0x0100600c, 4); patch(out.header, 12, 0x200, 4); patch(out.header, 16, body.size(), 4);
    out.header += body + table;
    out.cab1 = volumes[0];
    out.cab2 = volumes[1];
    return out;
}

inline Files disc(const Files& installed) {
    const SetupFiles s = make_setup(installed);
    Files out = s.loose;
    out["data1.hdr"] = s.header;
    out["data1.cab"] = s.cab1;
    out["data2.cab"] = s.cab2;
    out["Setup.exe"] = "setup program";
    out["directx.cab"] = "unrelated";
    return out;
}

// ---- disc images -----------------------------------------------------------------------------------------------
// ISO 9660 with short upper-case names, and Joliet with the real ones.
inline std::string make_iso(const Files& files, const std::string& date, bool joliet = true) {
    std::map<std::string, std::vector<std::string>> tree{{"", {}}}; // folder -> files
    std::vector<std::string> folders{""};
    for (const auto& [path, content] : files) {
        const size_t slash = path.rfind('/');
        const std::string folder = slash == path.npos ? "" : path.substr(0, slash);
        for (size_t at = folder.find('/'); !folder.empty(); at = folder.find('/', at + 1)) {
            const std::string f = folder.substr(0, at);
            if (tree.try_emplace(f).second) folders.push_back(f);
            if (at == folder.npos) break;
        }
        tree[folder].push_back(path);
    }
    const int trees = joliet ? 2 : 1;
    size_t next = 20;
    std::map<std::string, size_t> folder_at[2], file_at;
    for (int t = 0; t < trees; ++t) for (const auto& f : folders) folder_at[t][f] = next++;
    for (const auto& [path, content] : files) { file_at[path] = next; next += content.size() / 2048 + 1; }
    std::string out(next * 2048, '\0');
    const auto record = [&](std::string name, size_t sector, size_t size, bool folder) {
        std::string r(33, '\0');
        patch(r, 2, sector, 4); patch(r, 10, size, 4); r[25] = folder ? 2 : 0; r[32] = char(name.size());
        r += name;
        if (r.size() % 2) r += '\0';
        r[0] = char(r.size());
        return r;
    };
    const auto base = [](const std::string& p) { return p.substr(p.rfind('/') + 1); };
    for (int t = 0; t < trees; ++t) {
        int serial = 0;
        const auto spelled = [&](const std::string& path, bool folder) {
            std::string n = base(path);
            if (t == 1) { std::string wide; for (const char c : n + (folder ? "" : ";1")) { wide += '\0'; wide += c; } return wide; }
            for (char& c : n) c = char(std::toupper(c));
            if (const size_t dot = n.find('.'); !folder && (dot > 8 || n == "SETTINGSHELP.TXT")) n = n.substr(0, 5) + "~" + std::to_string(++serial) + n.substr(dot, 4);
            return n + (folder ? "" : ";1");
        };
        for (const auto& f : folders) {
            std::string d = record(std::string(1, '\0'), folder_at[t][f], 2048, true) + record("\1", folder_at[t][f.substr(0, f.rfind('/') == f.npos ? 0 : f.rfind('/'))], 2048, true);
            for (const auto& sub : folders) if (!sub.empty() && (sub.rfind('/') == sub.npos ? "" : sub.substr(0, sub.rfind('/'))) == f) d += record(spelled(sub, true), folder_at[t][sub], 2048, true);
            for (const auto& path : tree[f]) d += record(spelled(path, false), file_at[path], files.at(path).size(), false);
            if (d.size() > 2048) throw std::logic_error("fixture folder too large");
            out.replace(folder_at[t][f] * 2048, d.size(), d);
        }
        std::string v(2048, '\0');
        v[0] = t == 0 ? 1 : 2;
        v.replace(1, 5, "CD001");
        if (t == 1) v.replace(88, 3, "%/E");
        patch(v, 80, next, 4); patch(v, 128, 2048, 2);
        v.replace(156, 34, record(std::string(1, '\0'), folder_at[t][""], 2048, true));
        v.replace(813, 16, date);
        out.replace((16 + size_t(t)) * 2048, 2048, v);
    }
    const size_t end = (16 + size_t(trees)) * 2048;
    out[end] = char(255);
    out.replace(end + 1, 5, "CD001");
    for (const auto& [path, content] : files) out.replace(file_at[path] * 2048, content.size(), content);
    return out;
}

inline std::string raw_sectors(const std::string& iso) {
    std::string out;
    for (size_t i = 0; i < iso.size(); i += 2048) {
        out += std::string("\0\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\0", 12) + std::string("\0\2\0\1", 4) + iso.substr(i, 2048) + std::string(288, '\x55');
    }
    return out;
}
inline std::string msf(size_t frames) {
    return std::format("{:02}:{:02}:{:02}", frames / 75 / 60, frames / 75 % 60, frames % 75);
}

// ---- archives --------------------------------------------------------------------------------------------------
inline void make_archive(const fs::path& to, const Files& files, bool seven_zip = false) {
    fs::create_directories(to.parent_path());
    const auto old = ::uselocale(::newlocale(LC_CTYPE_MASK, "C.UTF-8", nullptr));
    ::archive* a = ::archive_write_new();
    seven_zip ? ::archive_write_set_format_7zip(a) : ::archive_write_set_format_zip(a);
    if (::archive_write_open_filename(a, to.c_str()) != ARCHIVE_OK) throw std::runtime_error("cannot write archive");
    for (const auto& [name, content] : files) {
        ::archive_entry* e = ::archive_entry_new();
        ::archive_entry_set_pathname_utf8(e, name.c_str());
        ::archive_entry_set_size(e, int64_t(content.size()));
        ::archive_entry_set_filetype(e, AE_IFREG);
        ::archive_entry_set_perm(e, 0644);
        ::archive_write_header(a, e);
        ::archive_write_data(a, content.data(), content.size());
        ::archive_entry_free(e);
    }
    ::archive_write_close(a);
    ::archive_write_free(a);
    ::freelocale(::uselocale(old));
}

// ---- catalogue -------------------------------------------------------------------------------------------------
inline const std::string kUsaDate = "2030010100000000", kEuDate = "2030020200000000";

// Known files with the digests of the synthetic game.
class Originals {
public:
    Originals() {
        const Files usa = game(Kind::Usa), eu = game(Kind::Eu);
        const auto digest = [&](const std::string& s) -> std::string_view { return texts_.emplace_back(detail::sha256_text(s)); };
        const auto row = [&](const std::string& path, Resource r, unsigned mask, const std::string& s) { files_.push_back({texts_.emplace_back(path), r, mask, s.size(), digest(s)}); };
        for (const auto& [path, content] : usa) {
            const Resource r = path.ends_with(".exe") || path.ends_with(".dll") ? Resource::Program : path.ends_with(".m13") ? Resource::Films : path.starts_with("level/") ? Resource::Levels : path.starts_with("MPlevel/") ? Resource::MultiplayerLevels
                : path.starts_with("Logos/") ? Resource::Logos : path.ends_with(".ini") ? Resource::Settings : path.ends_with(".x13") ? Resource::GameData : Resource::Manual;
            if (path == "Manual/Images/logo.gif") { row(path, r, detail::kUsa, content); continue; } // like the two extra pictures of the USA manual
            if (content == eu.at(path)) row(path, r, detail::kBoth, content);
            else { row(path, r, detail::kUsa, content); row(path, r, detail::kEu, eu.at(path)); }
        }
        row(std::string(image::kTextsFile), Resource::Texts, detail::kUsa, texts_file());
        for (const Kind k : {Kind::Usa, Kind::Eu})
            for (const auto& [n, pcm] : music(k)) row("music/track0" + std::to_string(n) + ".wav", Resource::Music, k == Kind::Usa ? detail::kUsa : detail::kEu, wav(pcm));
        Files eu_disc = eu;
        eu_disc.erase("Manual/Images/logo.gif");
        editions_ = {
            {"usa", "Synthetic USA", "USA", Program::Readable, digest(usa.at("Hooligans.exe")), digest(make_setup(usa).header), kUsaDate},
            {"eu", "Synthetic EU", "Europe", Program::CopyProtected, digest(eu.at("Hooligans.exe")), digest(make_setup(eu_disc).header), kEuDate},
            {"modified", "Synthetic RIP", "", Program::Cracked, digest(kCracked), "", ""},
        };
        catalogue_ = {editions_, files_};
        detail::catalogue_override = &catalogue_;
    }
    ~Originals() { detail::catalogue_override = nullptr; }
    Originals(const Originals&) = delete;
    Originals& operator=(const Originals&) = delete;
private:
    std::deque<std::string> texts_;
    std::vector<detail::KnownFile> files_;
    std::vector<detail::Edition> editions_;
    detail::Catalogue catalogue_;
};
} // namespace fixture
