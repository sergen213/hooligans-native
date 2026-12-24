#include <QCoreApplication>
#include <QDateTime>
#include <QHeaderView>
#include <QListWidget>
#include <QTableWidget>
#include "game/saves.h"
#include "launcher/media_picker.h"
#include "launcher/pages.h"
#include "launcher/theme.h"

namespace fs = std::filesystem;
namespace hgn::launcher {
namespace {
// "20261223-154210" and an optional suffix as a local date and a note.
QString backup_name(const fs::path& path) {
    const QString name = qs(path.filename());
    const auto time = QDateTime::fromString(name.left(15), "yyyyMMdd-HHmmss");
    if (!time.isValid()) return name;
    const QString date = QLocale().toString(time, QLocale::ShortFormat);
    return name.size() > 15 ? QCoreApplication::translate("SavesPage", "%1 (made automatically)").arg(date) : date;
}

std::vector<fs::path> list_backups(const fs::path& root) { // newest first
    std::vector<fs::path> out;
    std::error_code ec;
    for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
        if (std::error_code type; it->is_directory(type) && game::profiles_file(it->path())) out.push_back(it->path());
    std::ranges::sort(out, std::greater{});
    return out;
}

class SavesView : public Page {
    Q_DECLARE_TR_FUNCTIONS(SavesPage)
public:
    explicit SavesView(Context& context) : Page(tr("Saves")), context_(context) {
        banner_ = new Banner;
        body->addWidget(banner_);
        auto* import = button(tr("Import saves…"), "disc");
        import->setObjectName("import_saves");
        auto* open = button(tr("Open save folder"), "folder");
        auto* card = new Card(tr("Your saves"));
        players_ = text_label({}, "facts");
        players_->setObjectName("players");
        card->body->addWidget(players_);
        table_ = new QTableWidget(0, 5);
        table_->setObjectName("saves");
        table_->setAccessibleName(tr("Your saves"));
        table_->setHorizontalHeaderLabels({tr("Name"), tr("Player"), tr("Mission"), tr("Saved"), tr("State")});
        table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        table_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        table_->horizontalHeader()->setHighlightSections(false);
        table_->verticalHeader()->hide();
        table_->setShowGrid(false);
        table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table_->setSelectionBehavior(QAbstractItemView::SelectRows);
        table_->setTabKeyNavigation(false);
        empty_ = text_label({}, "muted");
        empty_->setObjectName("no_saves");
        card->body->addWidget(table_);
        card->body->addWidget(empty_);
        card->body->addLayout(button_row({import, open}));
        card->body->addWidget(text_label(tr("Import takes over the players and saves of another game folder or backup. Saves belong to their players, so both are replaced together; what you have now is backed up first, and the source is only read."), "muted"));
        body->addWidget(card);

        auto* backups = new Card(tr("Backups"));
        backup_list_ = new QListWidget;
        backup_list_->setObjectName("backups");
        backup_list_->setAccessibleName(tr("Backups"));
        no_backups_ = text_label(tr("No backups yet."), "muted");
        backups->body->addWidget(backup_list_);
        backups->body->addWidget(no_backups_);
        backup_ = button(tr("Back up now"));
        backup_->setObjectName("backup");
        restore_ = button(tr("Restore selected…"));
        restore_->setObjectName("restore");
        auto* open_backups = button(tr("Open backup folder"), "folder");
        backups->body->addLayout(button_row({backup_, restore_, open_backups}));
        body->addWidget(backups);

        auto* place = new Card(tr("Save folder"));
        folder_ = text_label({}, "facts");
        folder_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        place->body->addWidget(folder_);
        auto* change = button(tr("Change…"));
        standard_ = button(tr("Use the standard folder"));
        place->body->addLayout(button_row({change, standard_}));
        body->addWidget(place);

        connect(import, &QPushButton::clicked, this, [this] {
            choose_folder(this, tr("Choose the game folder or save folder to import from"), [this](const fs::path& from) {
                if (table_->rowCount() == 0 && !game::profiles_file(context_.save_dir())) return take(from, tr("Saves imported"));
                ask(this, tr("Replace your saves?"), tr("Players and saves are replaced by those in %1. The present ones are backed up first.").arg(qs(from)), tr("Import"), [this, from] { take(from, tr("Saves imported")); });
            });
        });
        connect(open, &QPushButton::clicked, this, [this] { open_folder(context_.save_dir()); });
        connect(open_backups, &QPushButton::clicked, this, [this] { open_folder(context_.backup_dir()); });
        connect(backup_list_, &QListWidget::currentRowChanged, this, [this](int row) { restore_->setEnabled(row >= 0); });
        connect(backup_, &QPushButton::clicked, this, [this] {
            if (context_.busy()) return;
            run_async(context_, this, [root = context_.save_dir(), to = context_.backup_dir()] { return game::backup_saves(root, to); }, [this](const game::BackupResult& r) {
                refresh();
                if (r.ok) banner_->show_message(Tone::Good, tr("Backup made"), qs(r.folder));
                else banner_->show_message(r.nothing ? Tone::Info : Tone::Bad, r.nothing ? tr("There are no saves to back up") : tr("The backup was not made"), QString::fromStdString(r.detail));
            });
        });
        connect(restore_, &QPushButton::clicked, this, [this] {
            const int row = backup_list_->currentRow();
            if (row < 0) return;
            const fs::path chosen = backups_[size_t(row)];
            ask(this, tr("Restore this backup?"), tr("Your saves go back to %1. The present saves are backed up first.").arg(backup_name(chosen)), tr("Restore"), [this, chosen] { take(chosen, tr("Backup restored")); });
        });
        connect(change, &QPushButton::clicked, this, [this] {
            choose_folder(this, tr("Choose the save folder"), [this](const fs::path& dir) {
                if (!context_.set_save_dir(dir)) banner_->show_message(Tone::Bad, tr("The save folder cannot be in the original game folder"), tr("That folder is never changed. To use the saves in it, choose Import saves."));
            });
        });
        connect(standard_, &QPushButton::clicked, this, [this] { context_.settings.change([](Settings& s) { s.save_dir.clear(); }); });
        connect(&context_, &Context::installation_changed, this, [this] { refresh(); });
        connect(&context_.settings, &SettingsStore::changed, this, [this] { if (context_.save_dir() != shown_dir_) refresh(); });
        refresh();
    }

protected:
    void showEvent(QShowEvent* e) override { refresh(); Page::showEvent(e); }

private:
    void take(const fs::path& from, const QString& headline) {
        if (context_.busy()) return;
        run_async(context_, this, [from, root = context_.save_dir(), backups = context_.backup_dir()] { return game::import_saves(from, root, backups); }, [this, headline](const game::ImportResult& r) {
            refresh();
            if (!r.ok) return banner_->show_message(Tone::Bad, tr("Nothing was changed"), QString::fromStdString(r.detail));
            QStringList lines{tr("%n players", nullptr, r.profiles) + ", " + tr("%n saves", nullptr, r.saves)};
            if (!r.damaged.empty()) lines << tr("%n damaged saves were left out:", nullptr, int(r.damaged.size()));
            for (size_t i = 0; i < std::min<size_t>(5, r.damaged.size()); ++i) lines << qs(r.damaged[i].file.filename());
            if (!r.backup.empty()) lines << tr("The saves from before are kept in %1").arg(qs(r.backup));
            banner_->show_message(r.damaged.empty() ? Tone::Good : Tone::Warn, headline, lines.join('\n'));
        });
    }

    void refresh() {
        shown_dir_ = context_.save_dir();
        const auto file = game::profiles_file(shown_dir_);
        std::string why;
        const auto profiles = file ? game::read_profiles(*file, why) : std::nullopt;
        const auto saves = game::list_saves(shown_dir_);
        QStringList players;
        if (profiles)
            for (const auto& p : profiles->players) players << tr("%1 (%2): missions up to %3 of 11").arg(QString::fromStdString(p.name), p.club.empty() ? tr("no club name") : QString::fromStdString(p.club)).arg(p.unlocked_mission + 1);
        else if (file) players << tr("The player file cannot be read: %1").arg(QString::fromStdString(why));
        players_->setText(players.join('\n'));
        players_->setVisible(!players.isEmpty());

        table_->setRowCount(int(saves.size()));
        for (int row = 0; row < int(saves.size()); ++row) {
            const auto& s = saves[size_t(row)];
            const bool known = profiles && s.profile >= 0 && size_t(s.profile) < profiles->players.size();
            const auto& t = s.saved;
            const QDateTime when(QDate(t.year, t.month, t.day), QTime(t.hour, t.minute, t.second));
            const QString columns[] = {s.title.empty() ? qs(s.file.stem()) : QString::fromStdString(s.title), known ? QString::fromStdString(profiles->players[size_t(s.profile)].name) : QString("–"),
                                       s.mission < 0 ? QString("–") : QString::number(s.mission + 1), when.isValid() ? QLocale().toString(when, QLocale::ShortFormat) : QString("–"), s.complete ? tr("complete") : tr("damaged")};
            for (int c = 0; c < 5; ++c) {
                auto* item = new QTableWidgetItem(columns[c]);
                item->setToolTip(QString("%1, %2").arg(qs(s.file.filename()), human_size(s.size)) + (s.problem.empty() ? QString() : "\n" + QString::fromStdString(s.problem)));
                if (!s.complete) item->setForeground(theme().bad);
                table_->setItem(row, c, item);
            }
        }
        table_->resizeRowsToContents();
        // As high as the content, up to about eight rows; longer lists scroll.
        int height = table_->horizontalHeader()->sizeHint().height() + 6;
        for (int row = 0; row < std::min(8, table_->rowCount()); ++row) height += table_->rowHeight(row);
        table_->setFixedHeight(height);
        table_->setVisible(!saves.empty());
        const auto& game_dir = context_.settings.get().game_dir;
        empty_->setText(!file && !game_dir.empty() && game::profiles_file(game_dir) ? tr("The game folder holds players and saves of its own. Import them to keep playing with them here.")
                                                                                   : tr("No saved games yet. Play the game, or import saves from an earlier installation."));
        empty_->setVisible(saves.empty());
        backups_ = list_backups(context_.backup_dir());
        backup_list_->clear();
        for (const auto& b : backups_) backup_list_->addItem(backup_name(b));
        backup_list_->setFixedHeight(std::max(1, int(std::min<size_t>(5, backups_.size()))) * std::max(20, backup_list_->sizeHintForRow(0)) + 8);
        backup_list_->setVisible(!backups_.empty());
        no_backups_->setVisible(backups_.empty());
        restore_->setEnabled(backup_list_->currentRow() >= 0);
        backup_->setEnabled(file || !saves.empty());
        folder_->setText(qs(shown_dir_));
        standard_->setEnabled(!context_.settings.get().save_dir.empty());
    }

    Context& context_;
    Banner* banner_;
    QTableWidget* table_;
    QLabel *players_, *empty_, *no_backups_, *folder_;
    QListWidget* backup_list_;
    QPushButton *backup_, *restore_, *standard_;
    fs::path shown_dir_;
    std::vector<fs::path> backups_;
};
} // namespace

QWidget* make_saves_page(Context& context) { return new SavesView(context); }
} // namespace hgn::launcher
