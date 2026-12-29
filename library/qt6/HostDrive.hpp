#pragma once
#include <QWidget>

#include "qt6/Shell.hpp"

// File ▸ Host Drive… on Qt (media/HostDrive): the folder chooser, starting
// at the folder kept for the running model (ShellProduct::hostDriveFolders),
// then the folder kept and mounted. Nothing happens when the chooser is cancelled.

namespace calcu::qt6 {

void chooseHostDriveFolder(Shell&, QWidget* parent);

} // namespace calcu::qt6
