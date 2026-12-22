#pragma once
#include <QString>

#include "qt6/HostFolders.hpp"
#include "settings/HostDirs.hpp"

// Where Calc-U-1403's Qt6 app finds its files: the host's folders and the
// settings file Calc-U-1403.ini in the platform's settings folder (the
// library's HostFolders over c1403::settingsDecl), and the bundled files
// (the ROM images loose in the app's data, its examples/ beside them:
// calcu::qt6::bundledDataDir). On the GUI thread.
namespace AppPaths {

// The host folders and the settings file of this run (opened at the first use).
calcu::qt6::HostFolders& folders();

// Folders of its own for this run instead of the platform's (the tests).
// Before anything reads a setting or a path.
void useHostDirs(const calcu::settings::HostDirs& dirs);
// The tests: a ROM folder, an examples folder, a media folder and a RAM card
// folder of their own, before the first use.
void useBundleDirs(const QString& roms, const QString& examples, const QString& media, const QString& cards);

// The folder of the bundled ROM images (read by DirectoryBundle).
QString romsDir();
// The bundled examples (examples/bundle.yaml and the files it lists).
QString examplesDir();
// The library's bundled media: the app's data, with floppies/ (the CE-140F's
// disks) and cassettes/ (the CE-126P's tape).
QString mediaDir();
// The bundled RAM cards of the PC-1360: loose in the app's data, as the ROMs.
QString cardsDir();

}  // namespace AppPaths
