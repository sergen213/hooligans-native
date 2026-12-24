#include "launcher/media_picker.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QMenu>
#include <QStandardPaths>
#include "launcher/widgets.h"

namespace hgn::launcher {
namespace {
struct T { Q_DECLARE_TR_FUNCTIONS(MediaPicker) };

void choose_file(QWidget* parent, const QString& title, const QString& filter, const MediaChosen& chosen) {
    const QString file = QFileDialog::getOpenFileName(parent, title, QStandardPaths::writableLocation(QStandardPaths::DownloadLocation), filter + ";;" + T::tr("All files (*)"));
    if (!file.isEmpty()) chosen(fp(file));
}
} // namespace

void choose_image(QWidget* parent, const MediaChosen& chosen) {
    choose_file(parent, T::tr("Choose the disc image"), T::tr("Disc images (%1)").arg("*.cue *.CUE *.iso *.ISO *.bin *.BIN"), chosen);
}
void choose_archive(QWidget* parent, const MediaChosen& chosen) {
    choose_file(parent, T::tr("Choose the archive"), T::tr("Archives (%1)").arg("*.zip *.ZIP *.7z *.7Z *.rar *.RAR"), chosen);
}
void choose_installer(QWidget* parent, const MediaChosen& chosen) {
    choose_file(parent, T::tr("Choose the installer"), T::tr("Original installer (%1)").arg("setup.exe Setup.exe SETUP.EXE data1.cab Data1.cab DATA1.CAB"), chosen);
}
void choose_folder(QWidget* parent, const QString& title, const MediaChosen& chosen) {
    const QString dir = QFileDialog::getExistingDirectory(parent, title, QDir::homePath());
    if (!dir.isEmpty()) chosen(fp(dir));
}
void choose_disc(Context& context, QWidget* parent, const MediaChosen& chosen) {
    if (context.busy()) return;
    run_async(context, parent, context.services.installer.detect_media, [parent, chosen](const std::vector<installer::MediaInfo>& discs) {
        if (discs.empty()) return show_problem(parent, T::tr("No disc with the game was found"), T::tr("Put the CD-ROM into the drive, wait a moment and try again."));
        if (discs.size() == 1) return chosen(discs[0].path);
        auto* menu = new QMenu(parent);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        for (const auto& disc : discs) QObject::connect(menu->addAction(QString("%1: %2").arg(qs(disc.path), QString::fromStdString(disc.label))), &QAction::triggered, parent, [chosen, path = disc.path] { chosen(path); });
        menu->popup(parent->mapToGlobal(parent->rect().bottomLeft()));
    });
}

void show_media_menu(Context& context, QWidget* button, const std::filesystem::path& known, const MediaChosen& chosen) {
    auto* menu = new QMenu(button);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    // Queued: a file dialog must not run inside the menu's own mouse event.
    const auto add = [&](const QString& name, std::function<void()> run) { QObject::connect(menu->addAction(name), &QAction::triggered, button, std::move(run), Qt::QueuedConnection); };
    std::error_code ec;
    if (!known.empty() && std::filesystem::exists(known, ec)) {
        add(T::tr("From %1").arg(qs(known.filename().empty() ? known : known.filename())), [chosen, known] { chosen(known); });
        menu->addSeparator();
    }
    add(T::tr("Disc image (ISO, BIN/CUE)…"), [button, chosen] { choose_image(button->window(), chosen); });
    add(T::tr("CD-ROM"), [&context, button, chosen] { choose_disc(context, button, chosen); });
    add(T::tr("Archive (ZIP, 7z, RAR)…"), [button, chosen] { choose_archive(button->window(), chosen); });
    add(T::tr("Folder…"), [button, chosen] { choose_folder(button->window(), T::tr("Choose a folder with original game files"), chosen); });
    menu->popup(button->mapToGlobal(button->rect().bottomLeft()));
}
} // namespace hgn::launcher
