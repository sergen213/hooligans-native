#pragma once
// Command-line installation management, shared by hooligans-native and scripts.
#include <optional>
#include <span>
#include <string>
#include "core/paths.h"

namespace hgn::installer {
enum class ExitCode : int {
    Ok = 0,
    Failed = 1,             // I/O error, or damaged data found while extracting
    Usage = 2,
    NotFound = 3,           // no such file, directory or installation
    BadMedia = 4,           // not Hooligans: Storm Over Europe, incomplete, parts missing, unsafe names, or does not fit
    NoSpace = 5,
    AlreadyImported = 6,
    Invalid = 7,            // validation found missing or damaged files
    Unsupported = 8,        // the files are intact (or were imported), but this program cannot be run
    Incomplete = 9,         // the files are intact (or were imported), but parts of the original game are missing
    Cancelled = 130,
};

// Commands (exactly one):
//   --import-media PATH              import from any medium: disc image, archive, drive, folder, installed game
//   --import-iso | --import-cue | --import-archive | --import-installer PATH   the same, but PATH must be of that kind
//       --supplement PATH            add what the medium lacks from another original; can be repeated
//       --replace                    import again over an existing import; saves and settings stay
//       --game-dir DIR               the parent directory of the new installation
//   --inspect-media [PATH]           what a medium holds; without PATH the discs in the drives
//   --supplement-installation PATH   add missing parts to an imported game
//   --validate-assets                quick check: every file present, right size, readable
//   --verify-installation            full check: SHA-256 of every file, whether it is complete and can be run
//   --repair-installation [PATH]     restore bad files; PATH defaults to the medium the game was imported from
//   --list-installations             imported, registered and detected installations
// Options: --game-dir DIR selects the installation (default: the configured one, else the first imported one);
//   --data-dir DIR replaces paths.data; --config-dir DIR replaces paths.config.
// Returns nullopt without side effects when args contain no command, so that these options can also
// be options of a normal start. args exclude argv[0] and options that only the main program knows; anything else
// unknown next to a command is a usage error. Results go to stdout, progress and errors to stderr. SIGINT and
// SIGTERM cancel cleanly while a command runs.
std::optional<int> run_cli(std::span<const std::string> args, Paths paths = Paths::from_environment());
} // namespace hgn::installer
