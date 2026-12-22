#include "AppPaths.hpp"

#include <QtGlobal>

#include <optional>
#include <utility>

#include "Product1403.hpp"
#include "qt6/BundledData.hpp"
#include "qt6/MacHost.hpp"

namespace AppPaths {

namespace {

struct BundleDirs {
    QString roms, examples, media, cards;
};

std::optional<BundleDirs>& chosenBundleDirs() {
    static std::optional<BundleDirs> dirs;
    return dirs;
}

// The app's data (calcu_qt6_app's place): the ROM images, examples/ below it.
QString bundledData() { return calcu::qt6::bundledDataDir(QStringLiteral("calc-u-1403")); }

} // namespace

calcu::qt6::HostFolders& folders() {
    // On macOS the settings base is the app's Application Support folder
    // as macOS gives it (inside the container of a sandboxed app).
    static calcu::qt6::HostFolders f(c1403::settingsDecl(),
#if defined(Q_OS_MACOS)
                                     [] { return calcu::qt6::macApplicationSupportFolder(); }
#else
                                     {}
#endif
    );
    return f;
}

void useHostDirs(const calcu::settings::HostDirs& dirs) { folders().useHostDirs(dirs); }
void useBundleDirs(const QString& roms, const QString& examples, const QString& media, const QString& cards) {
    chosenBundleDirs() = BundleDirs{roms, examples, media, cards};
}

QString romsDir() { return chosenBundleDirs() ? chosenBundleDirs()->roms : bundledData(); }
QString examplesDir() {
    return chosenBundleDirs() ? chosenBundleDirs()->examples : bundledData() + QStringLiteral("/examples");
}
QString mediaDir() { return chosenBundleDirs() ? chosenBundleDirs()->media : bundledData(); }
QString cardsDir() { return chosenBundleDirs() ? chosenBundleDirs()->cards : bundledData(); }

}  // namespace AppPaths
