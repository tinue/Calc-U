#include "qt6/HostDrive.hpp"

#include "media/HostDrive.hpp"
#include "shell/Inputs.hpp"

namespace calcu::qt6 {

void chooseHostDriveFolder(Shell& shell, QWidget* parent) {
    const QString dir =
        shell.choosers().folder(parent, QObject::tr("Host Drive"), shell.startFolder(media::kHostDrive));
    if (dir.isEmpty()) return;
    shell.host().send(shell::commands::kRememberFolder,
                      sessions::Value::object({{"kind", media::kHostDrive}, {"folder", dir.toStdString()}}));
    shell.sendChecked(media::kMountHostDriveCommand, sessions::Value::object({{"dir", dir.toStdString()}}));
}

} // namespace calcu::qt6
