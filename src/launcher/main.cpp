#include <QApplication>
#include <QCommandLineParser>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentRun>
#include <cstdio>
#include "core/log.h"
#include "launcher/main_window.h"
#include "version.h"

namespace fs = std::filesystem;
using namespace hgn;
using namespace hgn::launcher;

namespace {
InstallerApi native_installer() {
    return {installer::inspect, installer::detect_media, installer::import_media, installer::supplement, installer::repair, installer::validate,
            installer::list_installations, installer::detect_external, installer::register_directory};
}

// Beside the launcher when installed; build trees keep every program in its module's directory.
fs::path find_game_binary() {
    const fs::path here = fp(QCoreApplication::applicationDirPath());
    std::error_code ec;
    if (const fs::path build = here.parent_path() / "app" / "hooligans-native"; !fs::exists(here / "hooligans-native", ec) && fs::exists(build, ec)) return build;
    return here / "hooligans-native";
}
} // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("hooligans-launcher");
    QApplication::setApplicationVersion(HGN_VERSION);
    QGuiApplication::setDesktopFileName("hooligans-native");

    QCommandLineParser arguments;
    arguments.setApplicationDescription("Launcher for hooligans-native");
    arguments.addHelpOption();
    arguments.addVersionOption();
    const QCommandLineOption show("launcher", "Show the launcher even when it is set to be skipped.");
    const QCommandLineOption skip("skip-launcher", "Start the game at once when it is installed.");
    const QCommandLineOption import("import-media", "Open the import wizard with this disc image, archive, CD-ROM or folder.", "path");
    const QCommandLineOption config("config-dir", "Settings directory (default $XDG_CONFIG_HOME/hooligans-native).", "directory");
    const QCommandLineOption data("data-dir", "Imported games and saves (default $XDG_DATA_HOME/hooligans-native).", "directory");
    const QCommandLineOption language("language", "Language of the launcher, kept for the next start: auto, en, de or tr.", "code");
    arguments.addOptions({show, skip, import, config, data, language});
    arguments.process(app);
    const std::string code = arguments.value(language).toStdString();
    if (arguments.isSet(language) && code != "auto" && code != "en" && code != "de" && code != "tr") {
        std::fprintf(stderr, "unknown language: %s\n", code.c_str());
        return 2;
    }

    Paths paths = Paths::from_environment();
    std::vector<std::string> directories;
    for (const auto& [option, path] : {std::pair{&config, &paths.config}, {&data, &paths.data}}) {
        if (!arguments.isSet(*option)) continue;
        if (arguments.value(*option).isEmpty()) {
            std::fprintf(stderr, "--%s needs a value\n", qPrintable(option->names().first()));
            return 2;
        }
        *path = fs::absolute(fp(arguments.value(*option)));
        directories.insert(directories.end(), {"--" + option->names().first().toStdString(), path->string()});
    }
    log::open_file(paths.state / "logs" / "hooligans-launcher.log");
    installer::remove_stale_staging(paths);

    int result = 0;
    {
        MainWindow window({paths, native_installer(), find_game_binary(), directories});
        if (arguments.isSet(language)) window.context().settings.change([&](Settings& s) { s.launcher_language = code == "auto" ? "" : code; });
        const bool wants_import = arguments.isSet(import);
        const bool direct = !wants_import && !arguments.isSet(show) && (arguments.isSet(skip) || window.context().settings.get().skip_launcher);
        if (direct && window.context().ready()) {
            // The window stays hidden; it appears only if the game fails.
            window.stop_after_game();
            window.play();
            if (!window.game().running()) window.show();
        } else {
            window.show();
            if (wants_import) window.open_wizard(arguments.value(import));
        }
        result = QApplication::exec();
    }
    QThreadPool::globalInstance()->waitForDone();
    return result;
}
