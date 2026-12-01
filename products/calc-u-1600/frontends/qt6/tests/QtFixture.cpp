#include "QtFixture.hpp"

#include "AppPaths.hpp"
#include "AppSettings.hpp"
#include "media/SourceTreeFloppies.hpp"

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
    // The library's disks in floppies/, as the app bundles them.
    fs::create_directories(bundle / calcu::media::kBundledFloppiesFolder);
    for (const auto& f : fs::directory_iterator(calcu::media::sourceTreeFloppies()))
        if (f.is_regular_file()) fs::copy_file(f.path(), bundle / calcu::media::kBundledFloppiesFolder / f.path().filename());
    const fs::path hostDrive = kProduct / "firmware/pc1600-hostdrive/PC1600-P1-B7-HOSTDRIVE.bin";
    if (fs::exists(hostDrive)) fs::copy_file(hostDrive, bundle / hostDrive.filename());
    if (romsMissingRun()) fs::remove(bundle / "PC1600-P2-B6-new.bin");
    AppPaths::useHostDirs(calcu::qt6::testing::ownHostDirs(root));
    AppPaths::useBundleDirs(cu1600::BundleDirs{bundle.generic_string(), (kProduct / "examples").generic_string()});
}

} // namespace

bool romsPresent() { return fs::exists(kProduct / "roms/PC1600-P0-B0-new.bin"); }
bool romsMissingRun() { return std::getenv("CALCU1600_QT_ROMS_MISSING") != nullptr; }

// A command waits for its reply, then 50 ms.
Fixture::Fixture(const char* startupModel, bool started) : WindowFixture(false, 50) {
    setupProcess();
    AppSettings::setStartupModelPreference(QString::fromLatin1(startupModel));
    window = std::make_unique<MainWindow>();
    window->setClipboardSink([this](const QImage& image, const QString& text) {
        clipboardImage = image;
        clipboardText = text;
    });
    open(QSize(1430, 1000), started, [] { return QStringLiteral("10 PRINT 1"); });
}

} // namespace qtfixture
