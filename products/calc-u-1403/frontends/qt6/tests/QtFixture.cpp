#include "QtFixture.hpp"

#include "AppPaths.hpp"
#include "Product1403.hpp"
#include "media/SourceTreeMedia.hpp"

#include <cstdlib>
#include <filesystem>
#include <variant>

namespace qtfixture {

namespace fs = std::filesystem;

namespace {

const fs::path kProduct = CALCU1403_DIR;

void setupProcess() {
    static bool done = false;
    if (done) return;
    done = true;
    const fs::path root = calcu::qt6::testing::processTempDir().path().toStdString();
    const fs::path roms = root / "roms";
    fs::create_directories(roms);
    if (!romsMissingRun())
        for (const auto& f : fs::directory_iterator(kProduct / "roms"))
            if (f.is_regular_file() && f.path().extension() == ".bin") fs::copy_file(f.path(), roms / f.path().filename());
    AppPaths::useHostDirs(calcu::qt6::testing::ownHostDirs(root));
    AppPaths::useBundleDirs(QString::fromStdString(roms.generic_string()),
                            QString::fromStdString((kProduct / "examples").generic_string()),
                            QString::fromStdString(calcu::media::sourceTreeMedia()),
                            QString::fromStdString((kProduct / "frontends/qt6/resources/cards").generic_string()));
}

} // namespace

bool romsPresent() { return fs::exists(kProduct / "roms/PC1403-INTROM.bin"); }
bool pc1360RomsPresent() { return fs::exists(kProduct / "roms/PC1360-CPU.bin"); }
bool romsMissingRun() { return std::getenv("CALCU1403_QT_ROMS_MISSING") != nullptr; }

// A command waits for the end of the operation, then 50 ms.
Fixture::Fixture(const char* startupModel, bool started) : WindowFixture(true, 50) {
    setupProcess();
    AppPaths::folders().file().set("startup", "model", startupModel);
    window = std::make_unique<MainWindow>();
    open(QSize(900, 700), started, [] { return QStringLiteral("PRINT 1"); });
}

calcu::harness::DisplayText Fixture::display() {
    const calcu::machine::DisplayOutput* d = window->host().display();
    calcu::machine::Machine* m = window->controller()->session().machineSession().machine();
    if (!d || !m) return {};
    // With the model's font: the PC-1360's is not the PC-140x's.
    const auto t = c1403::readDisplay(*d, window->controller()->app().displayFont(), m->descriptor());
    return t ? *t : calcu::harness::DisplayText{};
}

bool Fixture::displayShows(const std::string& text) {
    for (const auto& row : display().rows)
        if (row.find(text) != std::string::npos) return true;
    return false;
}

} // namespace qtfixture
