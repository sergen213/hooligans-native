#include <QApplication>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QSignalSpy>
#include <QSlider>
#include <QTableWidget>
#include <QTest>
#include <gtest/gtest.h>
#include "fixture.h"
#include "launcher/diagnostics.h"
#include "launcher/import_wizard.h"
#include "launcher/main_window.h"
#include "launcher/texts.h"
#include "saves/synthetic.h"

using namespace hgn;
using namespace hgn::launcher;
using namespace hgn::launcher::test;
using installer::Error;

namespace {
struct Ui : testing::Test {
    World world;
    std::unique_ptr<MainWindow> window;
    void SetUp() override {
        Settings s;
        s.launcher_language = "en";
        s.launcher_theme = "light";
        s.save(world.paths.config_file());
        world.installer.info = FakeInstaller::good_disc();
        script(world.binary, "exit 0\n");
    }
    MainWindow& open() {
        window = std::make_unique<MainWindow>(world.services());
        window->show();
        return *window;
    }
    void edit_config(auto&& f) { auto s = saved(); f(s); s.save(world.paths.config_file()); }
    Settings saved() const { return Settings::load(world.paths.config_file()); }
    template <class T = QWidget> T* find(const char* name) const {
        auto* w = window->centralWidget()->findChild<T*>(name);
        EXPECT_TRUE(w) << name;
        return w;
    }
    void click(const char* name) { QTest::mouseClick(find<QAbstractButton>(name), Qt::LeftButton); }
    bool on_step(ImportWizard::Step step) { return QTest::qWaitFor([&] { return window->wizard() && window->wizard()->step() == step && !window->context().busy(); }, 5000); }
    bool idle() { return QTest::qWaitFor([&] { return !window->context().busy(); }, 5000); }
    // Text of the message strips that can be seen.
    QString banners() const {
        QString out;
        for (auto* b : window->centralWidget()->findChildren<QFrame*>("banner"))
            if (b->isVisible()) for (auto* l : b->findChildren<QLabel*>()) out += l->accessibleName();
        return out;
    }
};
} // namespace

// ---- which screen opens ----
TEST_F(Ui, ValidInstallationOpensTheLauncherNotTheWizard) {
    const auto dir = world.install();
    edit_config([&](Settings& s) { s.game_dir = dir; });
    open();
    EXPECT_FALSE(window->wizard());
    EXPECT_EQ(window->page(), PlayPage);
    EXPECT_TRUE(find<QPushButton>("play")->isEnabled());
    EXPECT_EQ(find<QPushButton>("play")->text(), "Play");
}
TEST_F(Ui, NothingInstalledOpensTheWizard) {
    open();
    ASSERT_TRUE(window->wizard());
    EXPECT_EQ(window->wizard()->step(), ImportWizard::Source);
    click("skip"); // still usable without the game
    EXPECT_FALSE(window->wizard());
    EXPECT_EQ(find<QPushButton>("play")->text(), "Import the game");
    click("play");
    EXPECT_TRUE(window->wizard());
}
TEST_F(Ui, EarlierImportIsFoundWithoutConfiguration) {
    const auto dir = world.install();
    open();
    EXPECT_FALSE(window->wizard());
    window->context().settings.flush();
    EXPECT_EQ(saved().game_dir, dir);
}
TEST_F(Ui, MissingFolderFallsBackToAnotherImport) {
    const auto dir = world.install();
    edit_config([&](Settings& s) { s.game_dir = world.temp.path / "unplugged"; });
    open();
    EXPECT_FALSE(window->wizard());
    EXPECT_EQ(window->context().settings.get().game_dir, dir);
}
TEST_F(Ui, CopyInAPrefixIsUsedWithoutTheWizard) {
    world.installer.external = {FakeInstaller::at(world.temp.path / "prefix/Hooligans", false)};
    open();
    EXPECT_FALSE(window->wizard());
    EXPECT_EQ(window->context().settings.get().game_dir, world.installer.external[0].game_dir);
}
TEST_F(Ui, DamagedInstallationOpensTheInstallationPage) {
    const auto dir = world.install();
    world.installer.damaged = {dir};
    world.install("other-copy"); // a damaged choice is reported, never swapped silently
    edit_config([&](Settings& s) { s.game_dir = dir; });
    open();
    EXPECT_FALSE(window->wizard());
    EXPECT_EQ(window->page(), InstallationPage);
    EXPECT_TRUE(banners().contains("resource.x13")) << banners().toStdString();
    window->play();
    EXPECT_FALSE(window->game().running());
}

TEST_F(Ui, MissingArchiveOfAnImportSuggestsRepair) {
    const auto dir = world.install();
    world.installer.no_data = {dir};
    open(); // not configured: found as an earlier import, and still no wizard
    EXPECT_FALSE(window->wizard());
    EXPECT_EQ(window->page(), InstallationPage);
    EXPECT_TRUE(banners().contains("hooligans.x13: missing")) << banners().toStdString();
    EXPECT_TRUE(banners().contains("Repair"));
    EXPECT_FALSE(banners().contains("not supported"));
    EXPECT_TRUE(find("repair")->isEnabled());

    window->open_wizard(); // importing again leads to the same answer
    window->wizard()->use_in_place(dir);
    ASSERT_TRUE(on_step(ImportWizard::Finished));
    EXPECT_EQ(find<QLabel>("result_title")->text(), error_headline(Error::InvalidData));
}
TEST_F(Ui, ProtectedEditionIsPlayedWithWordsOfOurs) {
    const auto dir = world.install();
    world.installer.locked = {dir};
    edit_config([&](Settings& s) { s.game_dir = dir; });
    open();
    EXPECT_EQ(window->page(), PlayPage);
    EXPECT_EQ(find<QPushButton>("play")->text(), "Play");
    EXPECT_TRUE(window->context().ready());
    window->open_page(InstallationPage);
    EXPECT_TRUE(find("complete")->isVisible()); // the texts can come from another edition
    click("verify");
    ASSERT_TRUE(idle());
    EXPECT_TRUE(banners().contains("in order")) << banners().toStdString();
    EXPECT_TRUE(banners().contains("copy protection")) << banners().toStdString();
    EXPECT_TRUE(banners().contains("those of hooligans-native")) << banners().toStdString();
}
TEST_F(Ui, MissingOptionalPartsAreShownAndDoNotStopTheGame) {
    const auto dir = world.install();
    world.installer.lacks[dir] = {FakeInstaller::music()};
    open();
    EXPECT_EQ(window->page(), PlayPage);
    EXPECT_EQ(find<QPushButton>("play")->text(), "Play");
    EXPECT_TRUE(find<QLabel>("play_state")->text().contains("Music"));
    window->open_page(InstallationPage);
    EXPECT_TRUE(banners().contains("not complete")) << banners().toStdString();
    EXPECT_TRUE(find("complete")->isVisible());
    EXPECT_FALSE(banners().contains("in order"));
    click("verify");
    ASSERT_TRUE(idle());
    EXPECT_FALSE(banners().contains("in order"));
}

// ---- import wizard ----
TEST_F(Ui, ImportEndsWithPlay) {
    open();
    window->wizard()->open_media("/tmp/disc.cue");
    ASSERT_TRUE(on_step(ImportWizard::Check));
    EXPECT_TRUE(find<QPushButton>("import")->isEnabled());
    EXPECT_FALSE(find("in_place")->isVisible());
    world.installer.hold = true;
    click("import");
    ASSERT_TRUE(QTest::qWaitFor([&] { return world.installer.import_running.load(); }));
    EXPECT_EQ(window->wizard()->step(), ImportWizard::Working);
    world.installer.hold = false;
    ASSERT_TRUE(on_step(ImportWizard::Finished));
    EXPECT_EQ(world.installer.request.media, "/tmp/disc.cue");
    EXPECT_EQ(saved().game_dir, world.paths.installs() / "usa");
    EXPECT_TRUE(find("play")->isVisible());

    script(world.binary, "echo \"$@\" > '" + (world.temp.path / "arguments").string() + "'\n");
    QSignalSpy stopped(&window->game(), &GameRunner::stopped);
    click("play");
    ASSERT_TRUE(stopped.wait(5000));
    EXPECT_EQ(slurp(world.temp.path / "arguments"), "--skip-launcher\n");
    EXPECT_FALSE(window->wizard());
}
TEST_F(Ui, CancelledImportInstallsNothing) {
    open();
    window->wizard()->open_media("/tmp/disc.cue");
    ASSERT_TRUE(on_step(ImportWizard::Check));
    world.installer.hold = true;
    click("import");
    ASSERT_TRUE(QTest::qWaitFor([&] { return world.installer.import_running.load(); }));
    click("cancel");
    ASSERT_TRUE(on_step(ImportWizard::Check));
    EXPECT_TRUE(world.installer.saw_cancel);
    EXPECT_TRUE(saved().game_dir.empty());
    EXPECT_TRUE(find("import")->isEnabled()); // can be started again
}
TEST_F(Ui, FailedImportExplainsAndOffersRetry) {
    world.installer.import_error = Error::ExtractFailed;
    open();
    window->wizard()->open_media("/tmp/disc.cue");
    ASSERT_TRUE(on_step(ImportWizard::Check));
    click("import");
    ASSERT_TRUE(on_step(ImportWizard::Finished));
    EXPECT_EQ(find<QLabel>("result_title")->text(), error_headline(Error::ExtractFailed));
    EXPECT_FALSE(find("play")->isVisible());
    EXPECT_TRUE(saved().game_dir.empty());
    world.installer.import_error = Error::None;
    click("retry");
    ASSERT_TRUE(on_step(ImportWizard::Check));
}
TEST_F(Ui, UnusableMediaCannotBeImported) {
    open();
    auto* wizard = window->wizard();
    for (const auto code : {Error::UnknownMedia, Error::NotHooligans, Error::InvalidData, Error::Io}) {
        world.installer.info.code = code;
        wizard->open_media("/tmp/other.iso");
        ASSERT_TRUE(idle());
        EXPECT_EQ(wizard->step(), ImportWizard::Source);
        EXPECT_TRUE(banners().contains(error_headline(code)));
    }

    world.installer.info = FakeInstaller::good_disc();
    world.installer.info.missing_companions = {"Track 03.bin"};
    world.installer.info.code = Error::MissingCompanion;
    wizard->open_media("/tmp/disc.cue");
    ASSERT_TRUE(on_step(ImportWizard::Check));
    EXPECT_FALSE(find("import")->isEnabled());
    EXPECT_TRUE(banners().contains("Track 03.bin"));

    world.installer.info = FakeInstaller::good_disc();
    world.installer.info.required_bytes = uint64_t(1) << 60;
    click("back");
    wizard->open_media("/tmp/disc.cue");
    ASSERT_TRUE(on_step(ImportWizard::Check));
    EXPECT_FALSE(find("import")->isEnabled());

    world.installer.info = FakeInstaller::good_disc();
    world.installer.info.kind = installer::MediaKind::MusicFolder;
    click("back");
    wizard->open_media("/tmp/music");
    ASSERT_TRUE(idle());
    EXPECT_EQ(wizard->step(), ImportWizard::Source);
    EXPECT_TRUE(banners().contains("only music"));
}
TEST_F(Ui, IncompleteImportSaysSoAndCanBeCompleted) {
    world.installer.import_lacks = {FakeInstaller::music()};
    open();
    window->wizard()->open_media("/tmp/disc.iso");
    ASSERT_TRUE(on_step(ImportWizard::Check));
    click("import");
    ASSERT_TRUE(on_step(ImportWizard::Finished));
    EXPECT_NE(find<QLabel>("result_title")->text(), "Your game is ready");
    EXPECT_TRUE(find("play")->isVisible());
    ASSERT_TRUE(find("complete")->isVisible());

    window->wizard()->complete_with("/tmp/wrong.cue");
    ASSERT_TRUE(on_step(ImportWizard::Finished));
    EXPECT_EQ(find<QLabel>("result_title")->text(), error_headline(Error::Incompatible));
    EXPECT_TRUE(find("play")->isVisible()); // the installation is as good as before

    window->wizard()->complete_with("/tmp/disc.cue");
    ASSERT_TRUE(on_step(ImportWizard::Finished));
    EXPECT_EQ(find<QLabel>("result_title")->text(), "Your game is ready");
    EXPECT_FALSE(find("complete")->isVisible());
}
TEST_F(Ui, ModifiedCopyCanBeImported) {
    world.installer.info.program = installer::Program::Cracked;
    world.installer.info.original_texts = false;
    open();
    window->wizard()->open_media("/tmp/rip.zip");
    ASSERT_TRUE(on_step(ImportWizard::Check));
    EXPECT_TRUE(find<QPushButton>("import")->isEnabled());
    EXPECT_TRUE(find("add_original")->isVisible());
    EXPECT_TRUE(banners().contains("can be imported")) << banners().toStdString();
    EXPECT_TRUE(banners().contains("changed by somebody else")) << banners().toStdString();
}
TEST_F(Ui, CopyWithoutTheMainDataIsNotReady) {
    world.installer.import_lacks = {{installer::Resource::GameData, {"resource.x13"}, true, false}};
    open();
    window->wizard()->open_media("/tmp/rip.zip");
    ASSERT_TRUE(on_step(ImportWizard::Check));
    window->wizard()->add_supplement("/tmp/music.cue");
    ASSERT_TRUE(idle());
    click("import");
    ASSERT_TRUE(on_step(ImportWizard::Finished));
    EXPECT_EQ(world.installer.request.supplements, std::vector<fs::path>{"/tmp/music.cue"});
    EXPECT_FALSE(find("play")->isVisible());
    EXPECT_FALSE(find("retry")->isVisible()); // the import itself worked
    EXPECT_TRUE(find("complete")->isVisible());
    EXPECT_FALSE(window->context().ready());
    EXPECT_EQ(window->context().state.condition(), Condition::Incomplete);
    window->wizard()->complete_with("/tmp/usa.cue");
    ASSERT_TRUE(on_step(ImportWizard::Finished));
    EXPECT_TRUE(find("play")->isVisible());
}
TEST_F(Ui, ImportingTwiceOffersToReplace) {
    world.installer.import_error = Error::AlreadyImported;
    open();
    window->wizard()->open_media("/tmp/disc.cue");
    ASSERT_TRUE(on_step(ImportWizard::Check));
    click("import");
    ASSERT_TRUE(on_step(ImportWizard::Finished));
    EXPECT_FALSE(world.installer.request.replace);
    EXPECT_TRUE(find("play")->isVisible());
    click("again");
    ASSERT_TRUE(on_step(ImportWizard::Finished));
    EXPECT_TRUE(world.installer.request.replace);
    EXPECT_EQ(world.installer.request.replace_target, world.paths.installs() / "usa");
    EXPECT_FALSE(find("again")->isVisible());
}
TEST_F(Ui, ImportAgainRequestsOnlyTheSelectedInstallation) {
    world.install();
    const auto selected = world.install("usa-2");
    const auto media = world.temp.path / "Game.cue";
    put(media, "disc");
    world.installer.known.back().media = media;
    world.installer.import_error = Error::Incompatible;
    edit_config([&](Settings& s) { s.game_dir = selected; });
    open().open_page(InstallationPage);
    click("again");
    auto* menu = find("again")->findChild<QMenu*>();
    ASSERT_NE(menu, nullptr);
    ASSERT_FALSE(menu->actions().isEmpty());
    auto* from_disc = menu->actions().front();
    ASSERT_TRUE(from_disc->text().contains("Game.cue"));
    QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier, menu->actionGeometry(from_disc).center());
    ASSERT_TRUE(QTest::qWaitFor([&] { return banners().contains(error_headline(Error::Incompatible)); }, 5000));
    EXPECT_TRUE(world.installer.request.replace);
    EXPECT_EQ(world.installer.request.replace_target, selected);
    EXPECT_EQ(world.installer.request.media, media);
    EXPECT_EQ(window->context().state.installation->game_dir, selected);
}
TEST_F(Ui, GameFolderCanBeUsedInPlace) {
    const fs::path dir = world.temp.path / "C/Hooligans";
    fs::create_directories(dir);
    world.installer.info.kind = installer::MediaKind::GameFolder;
    open();
    window->wizard()->open_media(dir);
    ASSERT_TRUE(on_step(ImportWizard::Check));
    click("in_place");
    ASSERT_TRUE(on_step(ImportWizard::Finished));
    EXPECT_EQ(saved().game_dir, dir);
    window->open_page(InstallationPage);
    EXPECT_FALSE(find("repair")->isEnabled()); // never written to
}
TEST_F(Ui, DroppedCueSheetWinsOverItsTracks) {
    open();
    window->wizard()->open_paths({"/tmp/Track 01.bin", "/tmp/DISC.CUE", "/tmp/Track 02.bin"});
    ASSERT_TRUE(on_step(ImportWizard::Check));
    click("import");
    ASSERT_TRUE(on_step(ImportWizard::Finished));
    EXPECT_EQ(world.installer.request.media, "/tmp/DISC.CUE");
}
TEST_F(Ui, SearchAndDriveResultsLeadOn) {
    open();
    click("choose_disc");
    ASSERT_TRUE(idle());
    auto* box = window->findChild<QMessageBox*>("problem");
    ASSERT_TRUE(box);
    delete box;
    world.installer.discs = {FakeInstaller::good_disc()};
    world.installer.discs[0].path = "/dev/sr0";
    click("choose_disc");
    ASSERT_TRUE(on_step(ImportWizard::Check));
    click("back");
    world.installer.external = {FakeInstaller::at(world.temp.path / "prefix/Hooligans", false)};
    click("search");
    ASSERT_TRUE(idle());
    click("found");
    ASSERT_TRUE(on_step(ImportWizard::Finished));
    EXPECT_EQ(saved().game_dir, world.installer.external[0].game_dir);
}
TEST_F(Ui, ChosenDestinationReachesTheInstaller) {
    open();
    window->wizard()->open_media("/tmp/disc.cue");
    ASSERT_TRUE(on_step(ImportWizard::Check));
    find<QLineEdit>("destination")->setText("relative");
    EXPECT_FALSE(find("import")->isEnabled());
    const fs::path target = world.temp.path / "Büyük Disk";
    find<QLineEdit>("destination")->setText(qs(target));
    click("import");
    ASSERT_TRUE(on_step(ImportWizard::Finished));
    EXPECT_EQ(world.installer.request.destination_root, target);
}
TEST_F(Ui, ClosingDuringAnImportAsksFirst) {
    open();
    window->wizard()->open_media("/tmp/disc.cue");
    ASSERT_TRUE(on_step(ImportWizard::Check));
    world.installer.hold = true;
    click("import");
    ASSERT_TRUE(QTest::qWaitFor([&] { return world.installer.import_running.load(); }));
    window->close();
    EXPECT_TRUE(window->isVisible());
    auto* question = window->findChild<QMessageBox*>("question");
    ASSERT_TRUE(question);
    for (auto* b : question->buttons()) if (question->buttonRole(b) == QMessageBox::AcceptRole) b->click();
    ASSERT_TRUE(QTest::qWaitFor([&] { return !window->isVisible(); }));
    EXPECT_TRUE(world.installer.saw_cancel);
}

// ---- settings ----
TEST_F(Ui, OpeningEveryPageKeepsUnusualSettings) {
    edit_config([&](Settings& s) {
        s.game_dir = world.install();
        s.width = 1234; s.height = 777; s.fps_limit = 75; s.background_fps = 7; s.display = 5; s.audio_device = "Gone";
        s.mouse_sensitivity = 5.5; s.scroll_speed = 900; s.game_height = 900; s.log_level = "off";
    });
    std::ofstream(world.paths.config_file(), std::ios::app) << "[future]\noption = 1\n";
    const auto before = Settings::load(world.paths.config_file());
    open();
    for (int i = 0; i < PageCount; ++i) window->open_page(PageId(i));
    window->context().settings.change([](Settings& s) { s.vsync = false; });
    window->context().settings.flush();
    const auto after = saved();
    EXPECT_FALSE(after.vsync);
    EXPECT_EQ(std::tie(after.width, after.height, after.fps_limit, after.background_fps, after.display, after.audio_device, after.mouse_sensitivity, after.scroll_speed, after.game_height, after.log_level),
              std::tie(before.width, before.height, before.fps_limit, before.background_fps, before.display, before.audio_device, before.mouse_sensitivity, before.scroll_speed, before.game_height, before.log_level));
    IniFile ini;
    ini.load(world.paths.config_file());
    EXPECT_EQ(ini.get("future.option"), "1");
}
TEST_F(Ui, ProfilesAndSingleOptionsAreIndependent) {
    world.install();
    open();
    click("enhanced");
    window->context().settings.flush();
    EXPECT_EQ(saved().aspect, Aspect::Wide);
    EXPECT_EQ(saved().cursor, Cursor::Native);
    window->context().settings.change([](Settings& s) { s.cursor = Cursor::Original; }); // one improvement switched off
    EXPECT_FALSE(find<QAbstractButton>("enhanced")->isChecked());
    EXPECT_FALSE(find<QAbstractButton>("classic")->isChecked());
    EXPECT_EQ(window->context().settings.get().aspect, Aspect::Wide);
    click("enhanced");
    EXPECT_TRUE(window->context().settings.get().repair_scenery);
    window->open_page(DisplayPage);
    click("repair_scenery");
    EXPECT_FALSE(window->context().settings.get().repair_scenery);
    EXPECT_EQ(profile_of(window->context().settings.get()), Profile::Custom);
    window->open_page(PlayPage);
    click("classic");
    EXPECT_EQ(profile_of(window->context().settings.get()), Profile::Classic);
}
TEST_F(Ui, ControlsWorkFromTheKeyboard) {
    world.install();
    open();
    ASSERT_TRUE(QTest::qWaitForWindowActive(window.get()));
    QTest::keyClick(window.get(), Qt::Key_4, Qt::ControlModifier);
    ASSERT_EQ(window->page(), AudioPage);
    auto* slider = find<QSlider>("master_volume_slider");
    slider->setFocus();
    QTest::keyClick(slider, Qt::Key_Left);
    window->open_page(GameplayPage);
    QTest::keyClick(find("skip_launcher"), Qt::Key_Space);
    window->context().settings.flush();
    EXPECT_EQ(saved().master_volume, 95);
    EXPECT_TRUE(saved().skip_launcher);
}
TEST_F(Ui, LauncherLanguageChangesAtOnce) {
    world.install();
    open();
    const QString english = page_info(SavesPage).name;
    for (const char* language : {"de", "tr"}) {
        window->context().settings.change([&](Settings& s) { s.launcher_language = language; });
        ASSERT_TRUE(QTest::qWaitFor([&] { return page_info(SavesPage).name != english; }));
        window->context().settings.flush();
        EXPECT_EQ(saved().launcher_language, language);
        window->context().settings.change([](Settings& s) { s.launcher_language = "en"; });
        ASSERT_TRUE(QTest::qWaitFor([&] { return page_info(SavesPage).name == english; }));
    }
}

TEST_F(Ui, ResolutionBelongsToWindowedMode) {
    world.install();
    open();
    window->open_page(DisplayPage);
    for (const auto& [mode, enabled] : {std::pair{WindowMode::Fullscreen, false}, {WindowMode::Windowed, true}, {WindowMode::Borderless, false}}) {
        window->context().settings.change([&](Settings& s) { s.window_mode = mode; });
        EXPECT_EQ(find("resolution")->isEnabled(), enabled);
    }
}

// ---- saves page ----
TEST_F(Ui, SavesCanBeBackedUpAndRestored) {
    using namespace hgn::game::test;
    world.install();
    const fs::path file = world.paths.saves() / "save/Save000001.x13";
    put(world.paths.saves() / "Profiles", profiles({profile("ADA", 4)}));
    put(file, save("First"));
    open();
    window->open_page(SavesPage);
    auto* table = find<QTableWidget>("saves");
    ASSERT_EQ(table->rowCount(), 1);
    EXPECT_EQ(table->item(0, 0)->text(), "First");
    EXPECT_EQ(table->item(0, 1)->text(), "ADA");
    click("backup");
    ASSERT_TRUE(idle());
    put(file, save("Second"));
    auto* backups = find<QListWidget>("backups");
    ASSERT_EQ(backups->count(), 1);
    backups->setCurrentRow(0);
    click("restore");
    auto* question = window->findChild<QMessageBox*>("question");
    ASSERT_TRUE(question);
    for (auto* b : question->buttons()) if (question->buttonRole(b) == QMessageBox::AcceptRole) b->click();
    ASSERT_TRUE(idle());
    EXPECT_EQ(table->item(0, 0)->text(), "First");
    EXPECT_EQ(backups->count(), 2); // the saves from before the restore are kept
}
TEST_F(Ui, DamagedSavesAreMarked) {
    world.install();
    put(world.paths.saves() / "save/Save000001.x13", "damaged");
    put(world.paths.saves() / "Profiles", "damaged");
    open();
    window->open_page(SavesPage);
    auto* table = find<QTableWidget>("saves");
    ASSERT_EQ(table->rowCount(), 1);
    EXPECT_EQ(table->item(0, 4)->text(), "damaged");
    EXPECT_TRUE(find<QLabel>("players")->text().contains("cannot be read"));
}

TEST_F(Ui, SaveFolderInTheOriginalGameIsRefused) {
    const auto game = world.install();
    open();
    auto& context = window->context();
    fs::create_directories(game / "save");
    fs::create_directory_symlink(game, world.temp.path / "link");
    for (const auto& dir : {game, game / "save", world.temp.path / "link/save", world.paths.data / "other/.." / fs::relative(game, world.paths.data)}) {
        EXPECT_FALSE(context.set_save_dir(dir)) << dir;
        EXPECT_TRUE(context.settings.get().save_dir.empty());
    }
    EXPECT_TRUE(context.set_save_dir(game.string() + "-saves")); // a sibling with the same beginning
    EXPECT_EQ(context.settings.get().save_dir, game.string() + "-saves");
}

// ---- running the game ----
TEST_F(Ui, WindowHidesWhileTheGameRunsAndReturns) {
    world.install();
    script(world.binary, "sleep 0.3\n");
    open();
    window->play();
    ASSERT_TRUE(QTest::qWaitFor([&] { return !window->isVisible(); }));
    EXPECT_TRUE(window->game().running());
    ASSERT_TRUE(QTest::qWaitFor([&] { return window->isVisible(); }));
    EXPECT_FALSE(window->findChild<QMessageBox*>("problem"));
}
TEST_F(Ui, FailedGameShowsReasonAndLog) {
    world.install();
    for (const auto& [body, headline] : {std::pair{"echo no graphics device >&2; exit 3\n", "error code 3"}, {"kill -SEGV $$\n", "unexpectedly"}, {"", "could not be started"}}) {
        if (*body) script(world.binary, body);
        else fs::remove(world.binary);
        open();
        window->play();
        QMessageBox* box = nullptr;
        ASSERT_TRUE(QTest::qWaitFor([&] { return (box = window->findChild<QMessageBox*>("problem")) != nullptr; })) << headline;
        EXPECT_TRUE(window->isVisible());
        EXPECT_TRUE(box->text().contains(headline)) << box->text().toStdString();
        if (box->text().contains('3')) {
            EXPECT_TRUE(box->informativeText().contains("no graphics device"));
            EXPECT_TRUE(box->informativeText().contains(qs(world.paths.state / "logs"))) << box->informativeText().toStdString();
        }
        window.reset();
    }
}

TEST_F(Ui, DirectoryOptionsReachTheGameAndTheTools) {
    world.install();
    world.directory_arguments = {"--config-dir", "/a b"};
    script(world.binary, "for a; do echo \"$a\"; done > '" + (world.temp.path / "arguments").string() + "'\n");
    open();
    QSignalSpy stopped(&window->game(), &GameRunner::stopped);
    window->play();
    ASSERT_TRUE(stopped.wait(5000));
    EXPECT_EQ(slurp(world.temp.path / "arguments"), "--config-dir\n/a b\n--skip-launcher\n");
    window->open_page(DiagnosticsPage);
    click("self_test");
    ASSERT_TRUE(idle());
    EXPECT_TRUE(slurp(world.temp.path / "arguments").starts_with("--config-dir\n/a b\n--self-test\n"));
}

// ---- diagnostics ----
TEST(SelfTestReport, UnknownResultsAreNeverPasses) {
    const auto r = parse_self_test(R"({"tests":[{"name":"a","status":"PASS","duration_ms":12},{"name":"b","status":"pass"},{"name":"c"},{"name":"d","status":"BLOCKED","reason":"no GPU"}]})");
    ASSERT_TRUE(r.valid);
    EXPECT_EQ(r.count(TestStatus::Pass), 1);
    EXPECT_EQ(r.count(TestStatus::Unverified), 2);
    EXPECT_EQ(r.count(TestStatus::Blocked), 1);
    EXPECT_FALSE(parse_self_test("{").valid);
    EXPECT_FALSE(parse_self_test(R"({"tests":[]})").valid);
}
TEST_F(Ui, SelfTestResultsAreShownAsReported) {
    world.install();
    script(world.binary, R"(echo '{"tests":[{"name":"a","status":"PASS"},{"name":"b","status":"UNVERIFIED","reason":"later"}]}' > "$3"; exit 0)");
    open();
    window->open_page(DiagnosticsPage);
    click("self_test");
    ASSERT_TRUE(idle());
    auto* results = find<QTableWidget>("results");
    ASSERT_EQ(results->rowCount(), 2);
    EXPECT_EQ(results->item(1, 0)->text(), "UNVERIFIED");
    EXPECT_FALSE(banners().contains("All tests passed"));

    script(world.binary, R"(echo '{"tests":[{"name":"a","status":"PASS"}]}' > "$3"; exit 1)");
    click("self_test");
    ASSERT_TRUE(idle());
    EXPECT_FALSE(banners().contains("All tests passed")); // the exit code disagrees with the report
    EXPECT_TRUE(banners().contains("error code 1"));

    script(world.binary, "echo broken; exit 1\n");
    click("self_test");
    ASSERT_TRUE(idle());
    EXPECT_FALSE(results->isVisible());
    EXPECT_TRUE(banners().contains("no results")) << banners().toStdString();
}

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    qputenv("QT_QPA_PLATFORM", "offscreen"); // never a window on the desktop, also when started by hand
    qputenv("SDL_AUDIODRIVER", "dummy");
    QApplication app(argc, argv);
    QApplication::setQuitOnLastWindowClosed(false);
    return RUN_ALL_TESTS();
}
