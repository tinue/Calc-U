#pragma once
#include <QImage>
#include <QString>

#include <string>

#include "MainWindow.hpp"
#include "harness/DisplayText.hpp"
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
bool sc61860RomsPresent();   // the PC-1403H's
bool pc1360RomsPresent();
bool romsMissingRun();   // CALCU1600_QT_ROMS_MISSING is set

// The widget's picture as `name`.png in $CALCU1600_QT_SHOTS (the pictures
// for a review); nothing without it, a widget or a name.
void shoot(QWidget* w, const char* name);

struct Fixture : calcu::qt6::testing::WindowFixture<MainWindow> {
    explicit Fixture(const char* startupModel = "PC-1500A", bool started = true)
        : Fixture(startupModel, started, false, QSize(1430, 1000), "10 PRINT 1") {}

    // Copy Screen's picture and text.
    QImage clipboardImage;
    QString clipboardText;

protected:
    Fixture(const char* startupModel, bool started, bool commandWaitsIdle, QSize size, const char* clipboard);
};

// The window on an SC61860 model: a command waits until no operation runs,
// and the display is read as the session's `display` topic has it, with the
// ROM's glyphs.
struct Sc61860Fixture : Fixture {
    explicit Sc61860Fixture(const char* startupModel = "PC-1403H")
        : Fixture(startupModel, true, true, QSize(900, 700), "PRINT 1") {}

    calcu::harness::DisplayText display();        // its rows and the indicators that are on
    bool displayShows(const std::string& text);   // a row holds `text`
};

} // namespace qtfixture
