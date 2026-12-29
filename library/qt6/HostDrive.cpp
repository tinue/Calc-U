#include "qt6/HostDrive.hpp"

#include <QDir>
#include <QFileInfo>

#include "media/HostDrive.hpp"
#include "shell/Inputs.hpp"

namespace calcu::qt6 {

namespace {

// The folder itself, else the nearest one above it that is there: the chooser
// opens anywhere when its start is not there.
QString existingFolder(QString folder) {
    while (!folder.isEmpty() && !QDir(folder).exists()) {
        const QString above = QFileInfo(folder).path();
        if (above == folder) return QDir::homePath();
        folder = above;
    }
    return folder;
}

} // namespace

void chooseHostDriveFolder(Shell& shell, QWidget* parent) {
    const auto& folders = shell.product().hostDriveFolders;
    const auto own = folders.find(shell::read::text(shell.inputs().controlState, "model"));
    const std::string kind = own == folders.end() ? std::string(media::kHostDrive) : own->second;
    const QString dir = shell.choosers().folder(parent, QObject::tr("Host Drive"), existingFolder(shell.startFolder(kind)));
    if (dir.isEmpty()) return;
    shell.host().send(shell::commands::kRememberFolder,
                      sessions::Value::object({{"kind", kind}, {"folder", dir.toStdString()}}));
    shell.sendChecked(media::kMountHostDriveCommand, sessions::Value::object({{"dir", dir.toStdString()}}));
}

} // namespace calcu::qt6
