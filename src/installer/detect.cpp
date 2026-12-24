// Finding the game inside the Windows environments of other launchers. Read-only, and only at places they record or use.
#include "installer/internal.h"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include "core/log.h"

namespace hgn::installer {
namespace detail {
namespace {
struct Search {
    std::vector<fs::path> found;
    void try_directory(const fs::path& dir) {
        if (!dir.is_absolute() || !resolve_nocase(dir, kExeName) || !resolve_nocase(dir, kMainArchive)) return;
        std::error_code ec;
        const fs::path real = fs::canonical(dir, ec);
        if (!ec && !std::ranges::contains(found, real)) found.push_back(real);
    }
    void below(const fs::path& dir, int depth) {
        std::error_code ec, ignored;
        size_t entries = 0;
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end && entries < 2000; it.increment(ec), ++entries) {
            if (!it->is_directory(ignored) || it->is_symlink(ignored)) continue;
            try_directory(it->path());
            if (depth > 1) below(it->path(), depth - 1);
        }
    }
    // The setup offers a folder of the publisher or the game below the program files.
    void prefix(const fs::path& p) {
        const fs::path c = p / "drive_c";
        for (const char* programs : {"Program Files", "Program Files (x86)", "Games"}) below(c / programs, 2);
        below(c, 1);
    }
    void prefixes(const fs::path& dir) {
        std::error_code ec, ignored;
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
            if (it->is_directory(ignored)) prefix(it->path());
    }

    // One YAML file per game; only the "exe:" line matters, so no YAML parser. Relative paths are below "prefix:".
    void lutris(const fs::path& games) {
        std::error_code ec;
        for (fs::directory_iterator it(games, ec), end; !ec && it != end; it.increment(ec)) {
            if (it->path().extension() != ".yml") continue;
            std::ifstream in(it->path());
            std::string line, exe, prefix;
            const auto value = [&](std::string_view key) -> std::string {
                const size_t a = line.find_first_not_of(' ');
                if (a == line.npos || line.compare(a, key.size(), key) != 0) return {};
                std::string v = line.substr(a + key.size());
                v.erase(0, std::min(v.find_first_not_of(' '), v.size()));
                while (!v.empty() && (v.back() == ' ' || v.back() == '\r')) v.pop_back();
                if (v.size() >= 2 && (v[0] == '"' || v[0] == '\'') && v.back() == v[0]) v = v.substr(1, v.size() - 2);
                return v;
            };
            while (std::getline(in, line)) {
                if (auto v = value("exe:"); !v.empty()) exe = v;
                if (auto v = value("prefix:"); !v.empty()) prefix = v;
            }
            fs::path path = exe;
            if (path.is_relative()) path = fs::path(prefix) / path;
            if (ascii_lower(path.filename().native()) == ascii_lower(kExeName)) try_directory(path.parent_path());
        }
    }
};
} // namespace
} // namespace detail

std::vector<Installation> detect_external() {
    namespace fs = std::filesystem;
    try {
        const Paths paths = Paths::from_environment();
        const char* const h = std::getenv("HOME");
        if (!h || h[0] != '/') return {};
        const fs::path home = h, config = paths.config.parent_path(), data = paths.data.parent_path(), flatpak = home / ".var/app";
        detail::Search s;
        for (const fs::path& l : {data / "lutris/games", config / "lutris/games", flatpak / "net.lutris.Lutris/data/lutris/games", flatpak / "net.lutris.Lutris/config/lutris/games"}) s.lutris(l);
        s.prefix(home / ".wine");
        for (const fs::path& d : {data / "wineprefixes", data / "bottles/bottles", flatpak / "com.usebottles.bottles/data/bottles/bottles", home / "Games", home / "Games/Heroic/Prefixes", home / "Games/Heroic/Prefixes/default"}) s.prefixes(d);
        s.below(home / "Games", 1);
        std::vector<Installation> out;
        for (const auto& dir : s.found) out.push_back(detail::describe(paths, dir));
        return out;
    } catch (const std::exception& e) {
        log::error(log::Cat::Installer, "detecting installations: {}", e.what());
        return {};
    }
}
} // namespace hgn::installer
