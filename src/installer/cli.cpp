#include "installer/cli.h"
#include <algorithm>
#include <atomic>
#include <csignal>
#include <cstdio>
#include <print>
#include <unistd.h>
#include "core/config.h"
#include "installer/internal.h"

namespace hgn::installer {
namespace {
std::atomic<bool> g_cancel{false};
static_assert(std::atomic<bool>::is_always_lock_free, "set from a signal handler");

class CancelOnSignal {
public:
    CancelOnSignal() {
        g_cancel = false;
        struct sigaction a{};
        a.sa_handler = [](int) { g_cancel = true; };
        ::sigaction(SIGINT, &a, &old_int_);
        ::sigaction(SIGTERM, &a, &old_term_);
    }
    ~CancelOnSignal() {
        ::sigaction(SIGINT, &old_int_, nullptr);
        ::sigaction(SIGTERM, &old_term_, nullptr);
    }
private:
    struct sigaction old_int_{}, old_term_{};
};

// One line that rewrites itself on a terminal; a line every 10 % otherwise.
class ProgressPrinter {
public:
    void operator()(const Progress& p) {
        static constexpr const char* kNames[] = {"Reading medium", "Checking free space", "Unpacking archive", "Extracting", "Converting music", "Verifying", "Finishing", "Done"};
        const int percent = int(p.fraction * 100);
        if (p.stage == stage_ && percent / step_ == percent_ / step_) return;
        const bool new_stage = p.stage != stage_;
        stage_ = p.stage;
        percent_ = percent;
        if (tty_) std::print(stderr, "{}\r\x1b[K{:<20}{:3}%  {}", new_stage && open_ ? "\n" : "", kNames[int(p.stage)], p.stage == Stage::Done ? 100 : percent, p.current_file);
        else if (p.stage != Stage::Done) std::println(stderr, "{} {}%", kNames[int(p.stage)], percent);
        std::fflush(stderr);
        open_ = true;
    }
    void finish() { if (tty_ && open_) std::println(stderr, ""); open_ = false; }
private:
    const bool tty_ = ::isatty(STDERR_FILENO) == 1;
    const int step_ = tty_ ? 1 : 10;
    std::optional<Stage> stage_;
    int percent_ = 0;
    bool open_ = false;
};

int exit_code(Error e) {
    switch (e) {
    case Error::None: return int(ExitCode::Ok);
    case Error::NotFound: return int(ExitCode::NotFound);
    case Error::UnknownMedia: case Error::NotHooligans: case Error::MissingCompanion: case Error::InvalidData: case Error::Incompatible: return int(ExitCode::BadMedia);
    case Error::NoSpace: return int(ExitCode::NoSpace);
    case Error::Cancelled: return int(ExitCode::Cancelled);
    case Error::AlreadyImported: return int(ExitCode::AlreadyImported);
    case Error::ExtractFailed: case Error::Io: break;
    }
    return int(ExitCode::Failed);
}

int state_code(const Installation& i) { return int(!i.version.supported ? ExitCode::Unsupported : !i.missing.empty() ? ExitCode::Incomplete : ExitCode::Ok); }

int usage(std::string_view problem) {
    std::println(stderr, "{}\n"
        "Installation commands:\n"
        "  --import-media PATH [--game-dir PARENT] [--supplement PATH]... [--replace]\n"
        "      PATH: ISO or CUE/BIN image, ZIP/7z/RAR archive, CD-ROM drive, disc or game folder\n"
        "  --import-iso | --import-cue | --import-archive | --import-installer PATH  (one kind only)\n"
        "  --inspect-media [PATH]\n"
        "  --supplement-installation PATH             [--game-dir DIR]\n"
        "  --validate-assets | --verify-installation  [--game-dir DIR]\n"
        "  --repair-installation [PATH]               [--game-dir DIR]\n"
        "  --list-installations\n"
        "  --data-dir DIR   use DIR instead of $XDG_DATA_HOME/hooligans-native\n"
        "  --config-dir DIR   use DIR instead of $XDG_CONFIG_HOME/hooligans-native", problem);
    return int(ExitCode::Usage);
}

void print_missing(const std::vector<MissingResource>& missing) {
    for (const auto& m : missing) {
        std::string names;
        for (size_t i = 0; i < std::min<size_t>(m.files.size(), 4); ++i) names += (i ? ", " : "") + m.files[i];
        if (m.files.size() > 4) names += std::format(" and {} more", m.files.size() - 4);
        std::println("  {}: {}{}: {}", m.placeholder ? "incomplete" : "missing", to_string(m.resource), m.required ? " (required)" : "", names);
    }
}

// Names of files that anyone may have put there must not control the terminal.
std::string printable(std::string s) {
    for (char& c : s) if (uint8_t(c) < 0x20 || c == 0x7F) c = '?';
    return s;
}

void print_remarks(const Validation& v) {
    constexpr size_t kShown = 20;
    if (!v.additional.empty()) {
        std::println("Note: {} additional file(s), part of neither this edition nor the import:", v.additional.size());
        for (size_t i = 0; i < std::min(v.additional.size(), kShown); ++i) std::println("  {}", printable(v.additional[i]));
        if (v.additional.size() > kShown) std::println("  and {} more", v.additional.size() - kShown);
    }
    if (!v.ignored.empty()) {
        std::println("Not compared:");
        for (size_t i = 0; i < std::min(v.ignored.size(), kShown); ++i) std::println("  {}: {}", printable(v.ignored[i].path), v.ignored[i].reason);
        if (v.ignored.size() > kShown) std::println("  and {} more", v.ignored.size() - kShown);
    }
}

void print_installation(const Installation& i, std::string_view kind) {
    std::println("{}\n  version:   {}{}\n  directory: {}\n  kind:      {}{}\n  texts:     {}", i.id, i.version.label, i.version.supported ? "" : " [cannot be started]", i.game_dir.string(), kind,
        i.imported_at.empty() ? "" : ", imported " + i.imported_at, i.version.original_texts ? "of the original program" : "of hooligans-native");
    print_missing(i.missing);
}

void print_media(const MediaInfo& m) {
    std::println("{}\n  kind:      {}{}\n  edition:   {}{}\n  music:     {} tracks\n  needs:     {} MB", m.path.string(), to_string(m.kind), m.inside == MediaKind::Unknown ? "" : std::format(" with {}", to_string(m.inside)),
        m.label.empty() ? "unknown" : m.label, m.language.empty() ? "" : ", " + m.language, m.audio_tracks, m.required_bytes / 1'000'000);
    print_missing(m.missing);
    for (const auto& n : m.notes) std::println("  note: {}", n);
    if (!m.error.empty()) std::println("  error: {}", m.error);
}

int finish(const Result& r) {
    if (!r) std::println(stderr, "Error: {}", r.message);
    else if (!r.message.empty()) std::println("{}", r.message);
    return exit_code(r.error);
}

// The specific import commands exist for scripts that want to be sure what they were given.
bool is_kind(std::string_view command, MediaKind k) {
    if (command == "--import-iso") return k == MediaKind::IsoImage;
    if (command == "--import-cue") return k == MediaKind::CueSheet;
    if (command == "--import-archive") return k == MediaKind::Archive;
    if (command == "--import-installer") return k == MediaKind::Setup || k == MediaKind::DiscFolder;
    return true;
}
} // namespace

std::optional<int> run_cli(std::span<const std::string> args, Paths paths) {
    enum class Command { None, Import, Inspect, Supplement, Validate, Verify, Repair, List } command = Command::None;
    std::string media, game_dir, problem, import_command;
    ImportRequest request;
    const auto choose = [&](Command c) {
        if (command != Command::None) problem = "Only one installation command can be given.";
        command = c;
    };
    for (size_t i = 0; i < args.size(); ++i) {
        const size_t eq = args[i].starts_with("--") ? args[i].find('=') : std::string::npos;
        const std::string name = args[i].substr(0, eq);
        const auto value = [&](std::string& out, bool required) {
            if (eq != std::string::npos) out = args[i].substr(eq + 1);
            else if (i + 1 < args.size() && !args[i + 1].starts_with("--")) out = args[++i];
            if (required && out.empty()) problem = name + " needs a value.";
        };
        if (name == "--import-media" || name == "--import-iso" || name == "--import-cue" || name == "--import-archive" || name == "--import-installer") { choose(Command::Import); import_command = name; value(media, true); }
        else if (name == "--inspect-media") { choose(Command::Inspect); value(media, false); }
        else if (name == "--supplement-installation") { choose(Command::Supplement); value(media, true); }
        else if (name == "--repair-installation") { choose(Command::Repair); value(media, false); }
        else if (name == "--validate-assets") choose(Command::Validate);
        else if (name == "--verify-installation") choose(Command::Verify);
        else if (name == "--list-installations") choose(Command::List);
        else if (name == "--game-dir") value(game_dir, true);
        else if (name == "--replace") request.replace = true;
        else if (name == "--supplement") {
            std::string path;
            value(path, true);
            request.supplements.emplace_back(path);
        } else if (name == "--data-dir") {
            std::string dir;
            value(dir, true);
            if (!dir.empty()) paths.data = std::filesystem::absolute(dir);
        } else if (name == "--config-dir") {
            std::string dir;
            value(dir, true);
            if (!dir.empty()) paths.config = std::filesystem::absolute(dir);
        } else if (problem.empty()) problem = "Unknown option: " + args[i];
    }
    if (command == Command::None) return std::nullopt;
    if (command != Command::Import && (request.replace || !request.supplements.empty())) problem = "--supplement and --replace belong to an import.";
    if (!problem.empty()) return usage(problem);

    const CancelOnSignal signals;
    ProgressPrinter printer;
    const ProgressFn progress = [&](const Progress& p) { printer(p); };
    try {
        if (command == Command::Inspect) {
            const auto all = media.empty() ? detect_media() : std::vector{inspect(media)};
            if (all.empty()) std::println("No disc of the game was found in a drive.");
            for (const auto& m : all) print_media(m);
            return all.empty() ? int(ExitCode::NotFound) : exit_code(all.front().code);
        }
        remove_stale_staging(paths);
        if (command == Command::Import) {
            if (import_command != "--import-media") {
                const MediaInfo info = inspect(media);
                if (info.code == Error::None && !is_kind(import_command, info.kind)) {
                    std::println(stderr, "Error: \"{}\" is not what {} expects, but: {}. Use --import-media.", media, import_command, to_string(info.kind));
                    return int(ExitCode::BadMedia);
                }
            }
            request.media = media;
            request.destination_root = game_dir;
            const Result r = import_media(paths, request, progress, g_cancel);
            printer.finish();
            if (r.installation) print_installation(*r.installation, "imported");
            if (r && r.installation->version.supported) {
                Settings settings = Settings::load(paths.config_file());
                std::error_code ec;
                if (settings.game_dir.empty() || !std::filesystem::exists(settings.game_dir, ec)) {
                    settings.game_dir = r.installation->game_dir;
                    if (!settings.save(paths.config_file())) std::println(stderr, "Warning: {} could not be written.", paths.config_file().string());
                }
            }
            const int code = finish(r);
            return r ? state_code(*r.installation) : code;
        }

        const auto installations = list_installations(paths);
        if (command == Command::List) {
            for (const auto& i : installations) print_installation(i, i.managed ? "imported" : "used in place");
            size_t shown = installations.size();
            for (const auto& i : detect_external())
                if (!std::ranges::contains(installations, i.game_dir, &Installation::game_dir)) { print_installation(i, "detected, not registered"); ++shown; }
            if (shown == 0) std::println("No installations. Import one with --import-media PATH");
            return int(ExitCode::Ok);
        }

        std::optional<Installation> target;
        std::error_code ec;
        if (game_dir.empty()) {
            const auto configured = Settings::load(paths.config_file()).game_dir;
            if (!configured.empty() && std::filesystem::is_directory(configured, ec)) target = detail::describe(paths, configured);
            else if (!installations.empty()) target = installations.front();
        } else if (std::filesystem::is_directory(game_dir, ec)) target = detail::describe(paths, game_dir);
        if (!target) {
            std::println(stderr, "Error: {}", game_dir.empty() ? "No installation found. Import one with --import-media PATH" : std::format("\"{}\" is not a directory.", game_dir));
            return int(ExitCode::NotFound);
        }

        if (command == Command::Supplement) {
            const Result r = supplement(paths, *target, media, progress, g_cancel);
            printer.finish();
            const int code = finish(r);
            return r && r.installation ? state_code(*r.installation) : code;
        }
        if (command == Command::Repair) {
            if (media.empty()) {
                media = target->media.string();
                if (target->managed && (media.empty() || !std::filesystem::exists(media, ec))) return usage("The medium this game was imported from is gone; name it: --repair-installation PATH");
            }
            const Result r = repair(paths, *target, media, progress, g_cancel);
            printer.finish();
            return finish(r);
        }

        const Validation v = detail::validate(target->game_dir, command == Command::Verify, progress, &g_cancel);
        printer.finish();
        if (g_cancel) { std::println(stderr, "Cancelled."); return int(ExitCode::Cancelled); }
        std::println("{}\n{}", target->game_dir.string(), v.version.label);
        if (!v.version.original_texts) std::println("Names of teams, a few labels and the credits are those of hooligans-native.");
        for (const auto& i : v.issues) std::println("  {}: {}", i.file, i.detail);
        print_missing(v.missing);
        print_remarks(v);
        std::println("{} file(s) checked, {} problem(s). {}", v.checked_files, v.issues.size(), v.complete ? "The game is complete." : v.ok ? "The imported files are intact, but the game is not complete." : "");
        if (!v.ok) return int(ExitCode::Invalid);
        if (command == Command::Verify && !v.version.supported) { std::println("The game cannot be started."); return int(ExitCode::Unsupported); }
        return int(v.complete ? ExitCode::Ok : ExitCode::Incomplete);
    } catch (const std::exception& e) {
        printer.finish();
        std::println(stderr, "Error: {}", e.what());
        return int(ExitCode::Failed);
    }
}
} // namespace hgn::installer
