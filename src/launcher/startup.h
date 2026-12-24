#pragma once
#include "core/config.h"
#include "launcher/services.h"

namespace hgn::launcher {
enum class Route {
    Play,   // a usable installation: never show the wizard
    Repair, // the selected installation is there but cannot be played
    Import, // nothing usable on this computer
};

enum class Condition {
    Good,
    Playable,    // used in place, with problems only in files the game starts without
    Damaged,     // files the game needs are missing or changed; an import of ours can be repaired
    Unsupported, // its program cannot be run here
    Incomplete,  // imported from media without a usable program; another original can supply it
};
Condition condition_of(const installer::Installation&, const installer::Validation&);
inline bool can_play(Condition c) { return c == Condition::Good || c == Condition::Playable; }

struct Startup {
    Route route = Route::Import;
    std::optional<installer::Installation> installation;
    installer::Validation validation;
    Condition condition() const { return installation ? condition_of(*installation, validation) : Condition::Damaged; }
    bool switched = false;                  // another installation than the configured one was picked
    std::filesystem::path missing;          // the configured directory, when it no longer exists
};

// Order: configured directory, earlier imports, copies in Wine prefixes, then an import of ours that needs
// repair. Stores a new choice in settings.game_dir; the caller saves.
Startup resolve_startup(const Services&, Settings&);

// The registry entry for a directory, or one made up from the validation when it is not registered.
installer::Installation describe_installation(const Services&, const std::filesystem::path& game_dir, const installer::Validation&);
} // namespace hgn::launcher
