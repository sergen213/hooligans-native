#include <QCoreApplication>
#include <QDateTime>
#include <QProgressBar>
#include "launcher/media_picker.h"
#include "launcher/pages.h"
#include "launcher/texts.h"

namespace hgn::launcher {
namespace {
class InstallationView : public Page {
    Q_DECLARE_TR_FUNCTIONS(InstallationPage)
public:
    explicit InstallationView(Context& context) : Page(tr("Installation")), context_(context) {
        banner_ = new Banner;
        body->addWidget(banner_);
        auto* current = new Card(tr("Game files"));
        facts_ = text_label({}, "facts");
        facts_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        current->body->addWidget(facts_);
        job_title_ = text_label({}, "rowtitle");
        job_title_->hide();
        current->body->addWidget(job_title_);
        bar_ = new QProgressBar;
        bar_->setTextVisible(false);
        bar_->hide();
        job_text_ = new QLabel;
        job_text_->setObjectName("status");
        job_text_->hide();
        current->body->addWidget(bar_);
        current->body->addWidget(job_text_);
        verify_ = button(tr("Verify files"), "check");
        verify_->setObjectName("verify");
        repair_ = button(tr("Repair…"));
        repair_->setObjectName("repair");
        again_ = button(tr("Import again…"));
        again_->setObjectName("again");
        again_->setToolTip(tr("Replaces the imported game files. Saved games and settings stay."));
        open_ = button(tr("Open game folder"), "folder");
        auto* saves = button(tr("Open save folder"), "folder");
        cancel_ = button(tr("Cancel"));
        cancel_->hide();
        current->body->addLayout(button_row({verify_, repair_, again_, open_, saves, cancel_}));
        body->addWidget(current);

        parts_card_ = new Card(tr("Parts of the original game"));
        parts_ = new ResourceList;
        parts_->setObjectName("resources");
        parts_card_->body->addWidget(parts_);
        complete_ = button(tr("Add missing parts…"), "disc");
        complete_->setObjectName("complete");
        complete_->setToolTip(tr("Takes only what is missing from another original of yours."));
        parts_card_->body->addLayout(button_row({complete_}));
        body->addWidget(parts_card_);

        auto* add = new Card(tr("Add or change"));
        import_ = button(tr("Import…"), "disc");
        import_->setObjectName("import_another");
        add->add_row(tr("Import another original"), tr("From a disc image, CD-ROM, archive, installer or folder. Existing imports are kept."), import_);
        folder_ = button(tr("Choose folder…"));
        add->add_row(tr("Use another game folder"), tr("Switch to an installed or extracted copy. It is used where it is."), folder_);
        search_ = button(tr("Search"));
        add->add_row(tr("Search this computer"), tr("Looks for copies in Wine, Lutris, Bottles and Heroic."), search_);
        body->addWidget(add);

        list_card_ = new Card(tr("Other copies"));
        list_ = new QVBoxLayout;
        list_card_->body->addLayout(list_);
        body->addWidget(list_card_);

        connect(verify_, &QPushButton::clicked, this, [this] { verify(); });
        const auto media_button = [this](QPushButton* b, auto run) {
            connect(b, &QPushButton::clicked, this, [this, b, run] {
                if (context_.state.installation) show_media_menu(context_, b, context_.state.installation->media, [this, run](const std::filesystem::path& media) { (this->*run)(media); });
            });
        };
        media_button(repair_, &InstallationView::repair);
        media_button(again_, &InstallationView::import_again);
        media_button(complete_, &InstallationView::supplement);
        connect(saves, &QPushButton::clicked, this, [this] { open_folder(context_.save_dir()); });
        connect(open_, &QPushButton::clicked, this, [this] { if (context_.state.installation) open_folder(context_.state.installation->game_dir); });
        connect(cancel_, &QPushButton::clicked, this, [this] { if (progress_) { progress_->cancel = true; cancel_->setEnabled(false); } });
        connect(import_, &QPushButton::clicked, this, [this] { emit context_.wizard_requested({}); });
        connect(folder_, &QPushButton::clicked, this, [this] { choose_folder(this, tr("Choose the folder that contains Hooligans.exe"), [this](const std::filesystem::path& dir) { use(dir); }); });
        connect(search_, &QPushButton::clicked, this, [this] {
            run_async(context_, this, context_.services.installer.detect_external, [this](std::vector<installer::Installation> found) {
                detected_ = std::move(found);
                if (detected_.empty()) banner_->show_message(Tone::Info, tr("No other copy of the game was found."));
                refresh();
            });
        });
        poll_.setInterval(60);
        connect(&poll_, &QTimer::timeout, this, [this] {
            const auto p = progress_->get();
            job_title_->setText(stage_name(p.stage));
            bar_->setValue(int(p.fraction * 1000));
            job_text_->setText(job_text_->fontMetrics().elidedText(QString::fromStdString(p.current_file), Qt::ElideMiddle, std::max(60, bar_->width())));
        });
        connect(&context_, &Context::installation_changed, this, [this] { refresh(); });
        connect(&context_, &Context::busy_changed, this, [this] { refresh_buttons(); });
        refresh();
        if (context_.state.route == Route::Repair || context_.state.condition() == Condition::Playable || (context_.state.installation && !context_.state.validation.missing.empty())) show_validation(context_.state.validation);
        else if (context_.state.switched && (!context_.state.missing.empty() || !context_.state.installation->managed))
            banner_->show_message(Tone::Info, tr("Using the copy found on this computer"), context_.state.missing.empty() ? qs(context_.state.installation->game_dir) : tr("%1\nThe earlier folder is no longer there: %2").arg(qs(context_.state.installation->game_dir), qs(context_.state.missing)));
    }
    ~InstallationView() override { if (progress_) progress_->cancel = true; }

private:
    void refresh() {
        const auto& s = context_.state;
        if (s.installation) {
            const auto& i = *s.installation;
            const auto& v = s.validation.version;
            QStringList lines;
            const QString state = s.condition() == Condition::Damaged ? tr("damaged") : !v.supported ? tr("cannot be started") : !s.validation.missing.empty() ? tr("playable, parts missing") : tr("ready");
            lines << edition_label(v.label.empty() ? i.version : v) + " – " + state;
            lines << tr("Folder: %1").arg(qs(i.game_dir));
            lines << (i.managed ? tr("Imported by this program: %1").arg(QLocale().toString(QDateTime::fromString(QString::fromStdString(i.imported_at), Qt::ISODate).toLocalTime(), QLocale::ShortFormat)) : tr("Used in place, not managed by this program"));
            if (!i.media.empty()) lines << tr("Imported from: %1").arg(qs(i.media));
            parts_->show_resources(s.validation.missing, v.program, false);
            facts_->setText(lines.join('\n'));
        } else facts_->setText(tr("No game files yet. Import them to play."));
        parts_card_->setVisible(s.installation.has_value());
        while (auto* item = list_->takeAt(0)) { delete item->widget(); delete item; }
        auto all = context_.services.installer.list_installations(context_.services.paths);
        for (const auto& d : detected_)
            if (std::ranges::none_of(all, [&](const auto& k) { return k.game_dir == d.game_dir; })) all.push_back(d);
        int shown = 0;
        for (const auto& i : all) {
            if (s.installation && i.game_dir == s.installation->game_dir) continue;
            auto* row = new Card;
            auto* pick = button(tr("Use"));
            row->add_row(edition_label(i.version), qs(i.game_dir), pick);
            connect(pick, &QPushButton::clicked, this, [this, dir = i.game_dir] { use(dir); });
            list_->addWidget(row);
            ++shown;
        }
        list_card_->setVisible(shown > 0);
        refresh_buttons();
    }

    void refresh_buttons() {
        const bool idle = !context_.busy(), have = context_.state.installation.has_value();
        verify_->setEnabled(idle && have);
        const bool ours = have && context_.state.installation->managed;
        for (auto* b : {repair_, again_, complete_}) b->setEnabled(idle && ours);
        complete_->setVisible(have && (!context_.state.validation.missing.empty() || !context_.state.validation.version.supported));
        repair_->setToolTip(have && !ours ? tr("Only imported copies can be repaired here.") : QString());
        open_->setEnabled(have);
        for (auto* b : {import_, folder_, search_}) b->setEnabled(idle);
    }

    void use(const std::filesystem::path& dir) {
        run_async(context_, this, [services = context_.services, dir] { return services.installer.register_directory(services.paths, dir); }, [this](const installer::Result& r) {
            if (!r.installation) return banner_->show_message(Tone::Bad, error_headline(r.error), QString::fromStdString(r.message));
            context_.use_installation(*r.installation);
            if (context_.state.condition() == Condition::Good) banner_->show_message(Tone::Good, tr("The launcher now uses this copy"), qs(r.installation->game_dir));
            else show_validation(context_.state.validation);
        });
    }

    void show_validation(const installer::Validation& v) {
        const Condition condition = condition_of(*context_.state.installation, v);
        if (condition == Condition::Incomplete || condition == Condition::Unsupported)
            return banner_->show_message(Tone::Warn, condition == Condition::Incomplete ? tr("The game program is missing") : tr("This edition cannot be started"),
                                         program_text(v.version.program) + "\n" + tr("Import the USA edition, or add its program to this copy with “Add missing parts”."));
        if (v.ok && v.missing.empty()) return banner_->show_message(Tone::Good, tr("All files are in order"), tr("%n files checked.", nullptr, int(v.checked_files)));
        if (v.ok) return banner_->show_message(Tone::Warn, tr("The game can be played, but it is not complete"), tr("The list below shows what is missing. Add it from another original of yours."));
        QStringList lines;
        for (const auto& issue : v.issues) {
            if (lines.size() == 8) { lines << tr("and %n more", nullptr, int(v.issues.size()) - 8); break; }
            using enum installer::ValidationIssue::Kind;
            const QString what = issue.kind == Missing ? tr("missing") : issue.kind == WrongSize ? tr("wrong size") : issue.kind == Damaged ? tr("damaged") : tr("unreadable");
            lines << QString("%1: %2").arg(QString::fromStdString(issue.file), what);
        }
        const bool playable = condition == Condition::Playable;
        banner_->show_message(playable ? Tone::Warn : Tone::Bad, tr("%n files have a problem", nullptr, int(v.issues.size())), lines.join('\n') + "\n" +
                              (playable ? tr("The game starts without them, but something may be missing in it. Import your original to get a complete copy.")
                               : context_.state.installation->managed ? tr("Choose Repair to restore them from your original. Saved games are not touched.") : tr("Import your original to get a complete copy.")));
    }

    void busy_look(bool on, bool exact) {
        bar_->setRange(0, on && !exact ? 0 : 1000);
        bar_->setVisible(on);
        job_title_->setVisible(on);
        job_text_->setVisible(on);
        cancel_->setVisible(on && exact);
        cancel_->setEnabled(true);
    }

    void verify() {
        busy_look(true, false);
        job_title_->setText(tr("Reading every file…"));
        job_text_->clear();
        const auto dir = context_.state.installation->game_dir;
        run_async(context_, this, [validate = context_.services.installer.validate, dir] { return validate(dir, true); }, [this](const installer::Validation& v) {
            busy_look(false, false);
            context_.set_validation(v);
            show_validation(v);
        });
    }

    // Work on the current installation with an original as the source.
    template <class Work> void run_job(const std::filesystem::path& media, const QString& cancelled, Work work) {
        if (context_.busy()) return;
        progress_ = std::make_shared<SharedProgress>();
        busy_look(true, true);
        poll_.start();
        run_async(context_, this, [services = context_.services, i = *context_.state.installation, media, work, progress = progress_] {
            return work(services, i, media, [&](const installer::Progress& p) { progress->set(p); }, progress->cancel);
        }, [this, cancelled](const installer::Result& r) {
            poll_.stop();
            progress_.reset();
            busy_look(false, false);
            if (r.error == installer::Error::Cancelled) return banner_->show_message(Tone::Info, cancelled);
            if (!r) return banner_->show_message(Tone::Bad, error_headline(r.error), QString::fromStdString(r.message));
            if (r.installation) context_.state.installation = r.installation;
            verify(); // report what is on the disk now, not what the job intended
        });
    }
    void repair(const std::filesystem::path& media) {
        run_job(media, tr("Repair cancelled"), [](const Services& s, const installer::Installation& i, const auto& from, const installer::ProgressFn& progress, const std::atomic<bool>& cancel) { return s.installer.repair(s.paths, i, from, progress, cancel); });
    }
    void supplement(const std::filesystem::path& media) {
        run_job(media, tr("Nothing was added"), [](const Services& s, const installer::Installation& i, const auto& from, const installer::ProgressFn& progress, const std::atomic<bool>& cancel) { return s.installer.supplement(s.paths, i, from, progress, cancel); });
    }
    void import_again(const std::filesystem::path& media) {
        run_job(media, tr("Import cancelled; the installation is unchanged"), [](const Services& s, const installer::Installation& i, const auto& from, const installer::ProgressFn& progress, const std::atomic<bool>& cancel) {
            return s.installer.import_media(s.paths, {.media = from, .destination_root = i.game_dir.parent_path(), .supplements = {}, .replace = true}, progress, cancel);
        });
    }

    Context& context_;
    Banner* banner_;
    QLabel *facts_, *job_title_, *job_text_;
    QProgressBar* bar_;
    QPushButton *verify_, *repair_, *again_, *complete_, *open_, *cancel_, *import_, *folder_, *search_;
    Card *list_card_, *parts_card_;
    ResourceList* parts_;
    QVBoxLayout* list_;
    QTimer poll_;
    std::shared_ptr<SharedProgress> progress_;
    std::vector<installer::Installation> detected_;
};
} // namespace

QWidget* make_installation_page(Context& context) { return new InstallationView(context); }
} // namespace hgn::launcher
