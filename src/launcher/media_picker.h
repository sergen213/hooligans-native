#pragma once
#include <QWidget>
#include "launcher/context.h"

namespace hgn::launcher {
using MediaChosen = std::function<void(const std::filesystem::path&)>;
// Each asks for one kind of original and calls back with the path the user picked, or not at all.
void choose_image(QWidget* parent, const MediaChosen&);     // ISO and BIN/CUE
void choose_archive(QWidget* parent, const MediaChosen&);
void choose_installer(QWidget* parent, const MediaChosen&);
void choose_folder(QWidget* parent, const QString& title, const MediaChosen&);
void choose_disc(Context&, QWidget* parent, const MediaChosen&); // drives and mounted discs that hold the game
// All of them as a menu below a button. known: where the installation came from, offered first while it is there.
void show_media_menu(Context&, QWidget* button, const std::filesystem::path& known, const MediaChosen&);
} // namespace hgn::launcher
