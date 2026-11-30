#pragma once
#include <QImage>
#include <QString>

#include "MainWindow.hpp"
#include "qt6/tests/WindowFixture.hpp"

// The fixture of CalcU1600QtTests: the real window of
// Calc-U-1600, put together from the shell, over the product's session on
// the real ROMs, on the real clock, offscreen (the library's
// WindowFixture). Once per process: a temporary home and settings folder
// (nothing of the user's is read or written) and a bundle folder of its own
// with the ROM set, the module definitions and the host drive's ROM (with
// CALCU1600_QT_ROMS_MISSING one ROM file is left out). The file and folder
// dialogs, the browser and the clipboard are replaced by recorders.
namespace qtfixture {

bool romsPresent();
bool romsMissingRun();   // CALCU1600_QT_ROMS_MISSING is set

struct Fixture : calcu::qt6::testing::WindowFixture<MainWindow> {
    explicit Fixture(const char* startupModel = "PC-1500A", bool started = true);

    // Copy Screen's picture and text.
    QImage clipboardImage;
    QString clipboardText;
};

} // namespace qtfixture
