#include <QApplication>
#include <QLineEdit>
#include <QSignalSpy>
#include <QStyleHints>
#include <QTest>
#include <gtest/gtest.h>
#include "fixture.h"
#include "launcher/import_wizard.h"
#include "launcher/main_window.h"
#include "launcher/texts.h"
#include "launcher/theme.h"

using namespace hgn;
using namespace hgn::launcher;
using namespace hgn::launcher::test;

namespace {
struct WizardLook : testing::Test {
    World world;
    std::unique_ptr<MainWindow> window;
    const fs::path target = world.temp.path / "Büyük Disk";
    const std::vector<fs::path> supplements{"/tmp/music.cue", "/tmp/films.zip"};

    template <class T = QPushButton> T* find(const char* name) const {
        return window->wizard()->findChild<T*>(name);
    }
    bool idle() const { return QTest::qWaitFor([this] { return !window->context().busy(); }, 5000); }
    void SetUp() override {
        Settings settings;
        settings.launcher_language = "en";
        settings.launcher_theme.clear();
        settings.save(world.paths.config_file());
        world.installer.info = FakeInstaller::good_disc();
        world.installer.info.missing = {FakeInstaller::music()};
        window = std::make_unique<MainWindow>(world.services());
        window->show();
        window->wizard()->open_media("/tmp/original.cue");
        ASSERT_TRUE(idle());
        ASSERT_EQ(window->wizard()->step(), ImportWizard::Check);
        for (const auto& path : supplements) {
            window->wizard()->add_supplement(path);
            ASSERT_TRUE(idle());
        }
        find<QLineEdit>("destination")->setText(qs(target));
        // The originals need not be mounted for the launcher to redraw their inspection results.
        world.installer.info.code = installer::Error::NotFound;
    }
    void expect_selection() const {
        EXPECT_EQ(window->wizard()->step(), ImportWizard::Check);
        EXPECT_TRUE(find<QLabel>("media_facts")->text().contains("original.cue"));
        for (const auto& path : supplements)
            EXPECT_TRUE(find<QLabel>("supplements")->text().contains(qs(path.filename())));
        EXPECT_EQ(find<QLineEdit>("destination")->text(), qs(target));
        EXPECT_TRUE(find("import")->isEnabled());
    }
    void expect_request() const {
        EXPECT_EQ(world.installer.request.media, "/tmp/original.cue");
        EXPECT_EQ(world.installer.request.supplements, supplements);
        EXPECT_EQ(world.installer.request.destination_root, target);
    }
};

TEST_F(WizardLook, LanguageAndThemeKeepSelectionsAndReplacementOffer) {
    const auto english = find("import")->text();
    window->context().settings.change([](Settings& s) { s.launcher_language = "de"; });
    ASSERT_TRUE(QTest::qWaitFor([&] { return find("import")->text() != english; }));
    expect_selection();
    const bool dark = !theme().dark;
    window->context().settings.change([&](Settings& s) { s.launcher_theme = dark ? "dark" : "light"; });
    ASSERT_TRUE(QTest::qWaitFor([&] { return theme().dark == dark; }));
    expect_selection();

    world.installer.import_error = installer::Error::AlreadyImported;
    find("import")->click();
    ASSERT_TRUE(idle());
    ASSERT_EQ(window->wizard()->step(), ImportWizard::Finished);
    expect_request();
    QSignalSpy selected(&window->context(), &Context::installation_changed);
    window->context().settings.change([](Settings& s) { s.launcher_language = "en"; });
    ASSERT_TRUE(QTest::qWaitFor([&] { return find("import")->text() == english && find("again")->isVisible(); }));
    ASSERT_EQ(window->wizard()->step(), ImportWizard::Finished);
    EXPECT_EQ(find<QLabel>("result_title")->text(), error_headline(installer::Error::AlreadyImported));
    EXPECT_TRUE(selected.isEmpty());
    find("again")->click();
    ASSERT_TRUE(idle());
    expect_request();
    EXPECT_TRUE(world.installer.request.replace);
    EXPECT_EQ(world.installer.request.replace_target, target / "usa");
    EXPECT_TRUE(find("play")->isVisible());
}

TEST_F(WizardLook, DesktopSchemeKeepsRawDestinationAndValidation) {
    auto* hints = QGuiApplication::styleHints();
    const bool desktop_dark = hints->colorScheme() == Qt::ColorScheme::Dark;
    apply_theme(desktop_dark ? "light" : "dark");
    find<QLineEdit>("destination")->setText("relative path ");
    hints->colorSchemeChanged(hints->colorScheme());
    ASSERT_TRUE(QTest::qWaitFor([&] { return theme().dark == desktop_dark; }));
    ASSERT_EQ(window->wizard()->step(), ImportWizard::Check);
    EXPECT_EQ(find<QLineEdit>("destination")->text(), "relative path ");
    EXPECT_FALSE(find("import")->isEnabled());
    find<QLineEdit>("destination")->setText(qs(target));
    expect_selection();
    find("import")->click();
    ASSERT_TRUE(idle());
    expect_request();
}

TEST_F(WizardLook, QueuedChangeWaitsForImportAndKeepsFailureAndRetry) {
    world.installer.import_error = installer::Error::ExtractFailed;
    world.installer.hold = true;
    const auto english = find("import")->text();
    window->context().settings.change([](Settings& s) { s.launcher_language = "de"; });
    find("import")->click(); // starts before the queued preference change is delivered
    QCoreApplication::processEvents();
    EXPECT_EQ(window->wizard()->step(), ImportWizard::Working);
    EXPECT_EQ(find("import")->text(), english);
    EXPECT_TRUE(window->context().busy());
    world.installer.hold = false;
    ASSERT_TRUE(idle());
    ASSERT_TRUE(QTest::qWaitFor([&] { return find("import")->text() != english && find("retry")->isVisible(); }));
    ASSERT_EQ(window->wizard()->step(), ImportWizard::Finished);
    EXPECT_EQ(find<QLabel>("result_title")->text(), error_headline(installer::Error::ExtractFailed));
    EXPECT_FALSE(world.installer.saw_cancel);
    world.installer.info = FakeInstaller::good_disc();
    find("retry")->click();
    ASSERT_TRUE(idle());
    EXPECT_EQ(window->wizard()->step(), ImportWizard::Check);
    EXPECT_TRUE(find<QLabel>("media_facts")->text().contains("original.cue"));
    EXPECT_EQ(find<QLineEdit>("destination")->text(), qs(target));
}
} // namespace
