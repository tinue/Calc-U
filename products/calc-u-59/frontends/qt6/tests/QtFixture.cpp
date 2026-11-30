#include "QtFixture.hpp"
#include "AppPaths.hpp"
#include "EmulatorController.hpp"
#include "settings/SettingsFile.hpp"
#include <filesystem>

namespace qtfixture {

bool romsPresent() { return std::filesystem::exists(CALCU59_DIR "/roms/TMC0571B.txt"); }

namespace {

// Folders of the test process's own: the user's settings and cards stay
// untouched (and their startup presets out of the tests).
void useOwnFolders() {
    static bool done = false;
    if (done) return;
    done = true;
    AppPaths::useHostDirs(calcu::qt6::testing::ownHostDirs(calcu::qt6::testing::processTempDir().path().toStdString()));
}

} // namespace

// A command waits for its reply, then 100 ms.
Fixture::Fixture(const char* model, bool started) : WindowFixture(false, 100) {
    useOwnFolders();
    AppPaths::useBundledExamplesDir(QStringLiteral(CALCU59_DIR "/examples"));
    AppPaths::file().set("startup", "model", model);
    window = std::make_unique<MainWindow>();
    open(QSize(1200, 900), started);
    if (started) run(500);   // the ROM's start-up
}

EmulatorController& Fixture::c() { return window->controller(); }

} // namespace qtfixture
