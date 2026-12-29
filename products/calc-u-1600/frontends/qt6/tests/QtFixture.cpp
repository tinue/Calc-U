#include "QtFixture.hpp"

#include "AppPaths.hpp"
#include "AppSettings.hpp"
#include "app/Families.hpp"
#include "media/SourceTreeMedia.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QPixmap>
#include <QWidget>
#include <cstdlib>
#include <filesystem>

namespace qtfixture {

namespace fs = std::filesystem;

namespace {

const fs::path kProduct = CALCU1600_DIR;

void setupProcess() {
    static bool done = false;
    if (done) return;
    done = true;
    const fs::path root = calcu::qt6::testing::processTempDir().path().toStdString();
    const fs::path bundle = root / "bundle";
    fs::create_directories(bundle);
    for (const fs::path dir : {kProduct / "roms", kProduct / "frontends/qt6/resources/cards"})
        for (const auto& f : fs::directory_iterator(dir))
            if (f.is_regular_file()) fs::copy_file(f.path(), bundle / f.path().filename());
    calcu::media::copySourceTreeMedia(bundle);   // the library's disks and tapes, as bundled
    const fs::path hostDrive = kProduct / "firmware/pc1600-hostdrive/PC1600-P1-B7-HOSTDRIVE.bin";
    if (fs::exists(hostDrive)) fs::copy_file(hostDrive, bundle / hostDrive.filename());
    if (fs::exists(CALCU1600_DEVICES_DIR)) fs::copy(CALCU1600_DEVICES_DIR, bundle / "devices");   // the PC-1500's host drive
    if (romsMissingRun())   // no model runs
        for (const auto& f : fs::directory_iterator(kProduct / "roms")) fs::remove(bundle / f.path().filename());
    AppPaths::useHostDirs(calcu::qt6::testing::ownHostDirs(root));
    AppPaths::useBundleDirs(cu1600::BundleDirs{bundle.generic_string(), (kProduct / "examples").generic_string()});
}

} // namespace

bool romsPresent() { return fs::exists(kProduct / "roms/PC1600-P0-B0-new.bin"); }
bool sc61860RomsPresent() { return fs::exists(kProduct / "roms/PC1403-INTROM.bin"); }
bool pc1360RomsPresent() { return fs::exists(kProduct / "roms/PC1360-CPU.bin"); }
bool romsMissingRun() { return std::getenv("CALCU1600_QT_ROMS_MISSING") != nullptr; }

void shoot(QWidget* w, const char* name) {
    const char* dir = std::getenv("CALCU1600_QT_SHOTS");
    if (!dir || !w || !*name) return;
    QCoreApplication::processEvents();
    w->grab().save(QDir(QString::fromLocal8Bit(dir)).filePath(QString::fromLatin1(name) + QStringLiteral(".png")));
}

// A command waits for its reply (`commandWaitsIdle`: and until no operation
// runs), then 50 ms.
Fixture::Fixture(const char* startupModel, bool started, bool commandWaitsIdle, QSize size, const char* clipboard)
    : WindowFixture(commandWaitsIdle, 50) {
    setupProcess();
    AppSettings::setStartupModelPreference(QString::fromLatin1(startupModel));
    window = std::make_unique<MainWindow>();
    window->setClipboardSink([this](const QImage& image, const QString& text) {
        clipboardImage = image;
        clipboardText = text;
    });
    open(size, started, [clipboard] { return QString::fromLatin1(clipboard); });
}

calcu::harness::DisplayText Sc61860Fixture::display() {
    const calcu::machine::DisplayOutput* d = window->host().display();
    calcu::machine::Machine* m = window->controller()->session().machineSession().machine();
    if (!d || !m) return {};
    return cu1600::familyDisplayText(*m, *d, window->controller()->app().displayFont());
}

bool Sc61860Fixture::displayShows(const std::string& text) {
    for (const auto& row : display().rows)
        if (row.find(text) != std::string::npos) return true;
    return false;
}

} // namespace qtfixture
