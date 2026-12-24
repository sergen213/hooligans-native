#pragma once
#include <filesystem>
#include <optional>
#include <string_view>

namespace hgn {
// XDG locations; environment overrides win, then the documented fallbacks.
struct Paths {
    std::filesystem::path data;   // $XDG_DATA_HOME/hooligans-native   (imported game, saves, art packs)
    std::filesystem::path config; // $XDG_CONFIG_HOME/hooligans-native
    std::filesystem::path cache;  // $XDG_CACHE_HOME/hooligans-native
    std::filesystem::path state;  // $XDG_STATE_HOME/hooligans-native  (logs, diagnostics)

    static Paths from_environment();
    std::filesystem::path saves() const { return data / "saves"; }
    std::filesystem::path installs() const { return data / "installations"; }
    std::filesystem::path config_file() const { return config / "config.ini"; }
    std::filesystem::path log_file() const { return state / "logs" / "hooligans-native.log"; }
};

// Resolves a Windows-style relative path below root ignoring ASCII case, one component at a time.
// Accepts '\\' and '/'. Rejects "..", absolute paths and drive letters. Returns the real path if every
// component exists; with allow_missing_leaf the last component may be missing and is returned as spelled.
std::optional<std::filesystem::path> resolve_nocase(const std::filesystem::path& root, std::string_view windows_path, bool allow_missing_leaf = false);
} // namespace hgn
