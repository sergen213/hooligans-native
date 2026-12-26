#include "launcher/texts.h"
#include <QCoreApplication>

namespace hgn::launcher {
namespace {
struct T { Q_DECLARE_TR_FUNCTIONS(Texts) };

QString kind_name(installer::MediaKind kind) {
    using enum installer::MediaKind;
    switch (kind) {
    case Unknown: break;
    case CdDevice: return T::tr("CD-ROM");
    case IsoImage: return T::tr("Disc image (ISO)");
    case CueSheet: return T::tr("Disc image (BIN/CUE)");
    case Archive: return T::tr("Archive");
    case DiscFolder: return T::tr("Disc contents in a folder");
    case Setup: return T::tr("Original installer");
    case GameFolder: return T::tr("Game folder");
    case MusicFolder: return T::tr("Music tracks only");
    }
    return T::tr("Unknown");
}
} // namespace

QString error_headline(installer::Error error) {
    using enum installer::Error;
    switch (error) {
    case None: return {};
    case NotFound: return T::tr("The file or folder was not found");
    case UnknownMedia: return T::tr("This kind of file is not known");
    case NotHooligans: return T::tr("This is not Hooligans: Storm Over Europe");
    case MissingCompanion: return T::tr("Part of the disc image is missing");
    case NoSpace: return T::tr("There is not enough free space");
    case ExtractFailed: return T::tr("The game files could not be unpacked");
    case Cancelled: return T::tr("Import cancelled");
    case InvalidData: return T::tr("The game files are incomplete or damaged");
    case Incompatible: return T::tr("These files belong to another edition");
    case AlreadyImported: return T::tr("This edition is already imported");
    case Io: return T::tr("The files could not be read or written");
    }
    return {};
}

QString stage_name(installer::Stage stage) {
    using enum installer::Stage;
    switch (stage) {
    case Inspect: return T::tr("Checking the original");
    case CheckSpace: return T::tr("Checking free space");
    case Unpack: return T::tr("Unpacking the archive");
    case Extract: return T::tr("Copying the game files");
    case Music: return T::tr("Copying the music");
    case Verify: return T::tr("Verifying every file");
    case Commit: return T::tr("Finishing");
    case Done: return T::tr("Done");
    }
    return {};
}

QString media_name(const installer::MediaInfo& m) {
    return m.kind == installer::MediaKind::Archive && m.inside != installer::MediaKind::Unknown ? T::tr("%1 with: %2").arg(kind_name(m.kind), kind_name(m.inside)) : kind_name(m.kind);
}

QString resource_name(installer::Resource r) {
    using enum installer::Resource;
    switch (r) {
    case Program: return T::tr("Original program");
    case GameData: return T::tr("Game data");
    case Levels: return T::tr("Campaign levels");
    case MultiplayerLevels: return T::tr("Multiplayer maps");
    case Logos: return T::tr("Team logos");
    case Films: return T::tr("Films");
    case Music: return T::tr("Music");
    case Settings: return T::tr("Original settings file");
    case Manual: return T::tr("Manual");
    case Texts: return T::tr("Original names and labels");
    }
    return {};
}

QString missing_text(const installer::MissingResource& m) {
    using enum installer::Resource;
    if (m.placeholder && m.resource == GameData) return T::tr("Changed: this copy has no sound effects and no voices, as in RIP versions");
    if (m.placeholder) return T::tr("Stand-ins or shortened files, as in RIP versions");
    switch (m.resource) {
    case GameData: return T::tr("Missing: the game cannot start without it");
    case Levels: return T::tr("Missing: %n campaign levels cannot be played", nullptr, int(m.files.size()));
    case MultiplayerLevels: return T::tr("Missing: %n multiplayer maps cannot be played", nullptr, int(m.files.size()));
    case Music: case Films: return T::tr("Missing: %n files", nullptr, int(m.files.size()));
    case Texts: return T::tr("Words of hooligans-native are used");
    case Program: case Logos: case Settings: case Manual: break;
    }
    return T::tr("Missing");
}

QString own_words_text(installer::Program p) {
    using enum installer::Program;
    QString reason;
    switch (p) {
    case CopyProtected: reason = T::tr("The program on this disc is locked by its copy protection, so its texts cannot be read.") + " "; break;
    case Cracked: reason = T::tr("The program in this copy was changed by somebody else. It is never used.") + " "; break;
    case Readable: case Unknown: break;
    }
    return reason + T::tr("The game is played without it. Names of teams, a few labels and the credits are those of hooligans-native; your own USA disc can add the original ones.");
}

QString edition_label(const installer::GameVersion& v) { return v.label.empty() ? T::tr("Unknown edition") : QString::fromStdString(v.label); }
} // namespace hgn::launcher
