#pragma once
#include <functional>
#include "core/paths.h"
#include "installer/installer.h"

namespace hgn::launcher {
// The installer functions as values, so tests can run every wizard state without original media.
struct InstallerApi {
    using Cancel = std::atomic<bool>;
    std::function<installer::MediaInfo(const std::filesystem::path& media)> inspect;
    std::function<std::vector<installer::MediaInfo>()> detect_media;
    std::function<installer::Result(const Paths&, const installer::ImportRequest&, const installer::ProgressFn&, const Cancel&)> import_media;
    std::function<installer::Result(const Paths&, const installer::Installation&, const std::filesystem::path& media, const installer::ProgressFn&, const Cancel&)> supplement, repair;
    std::function<installer::Validation(const std::filesystem::path& game_dir, bool full_hash)> validate;
    std::function<std::vector<installer::Installation>(const Paths&)> list_installations;
    std::function<std::vector<installer::Installation>()> detect_external;
    std::function<installer::Result(const Paths&, const std::filesystem::path& game_dir)> register_directory;
};

struct Services {
    Paths paths;
    InstallerApi installer;
    std::filesystem::path game_binary; // hooligans-native
    std::vector<std::string> directory_arguments; // --config-dir and --data-dir as given to the launcher; for every run of the game
};
} // namespace hgn::launcher
