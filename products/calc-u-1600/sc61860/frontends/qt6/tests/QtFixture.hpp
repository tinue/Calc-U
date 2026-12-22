#pragma once
#include <string>

#include "MainWindow.hpp"
#include "harness/DisplayText.hpp"
#include "qt6/tests/WindowFixture.hpp"

// The fixture of CalcU1403QtTests: the real window of Calc-U-1403, put
// together from the shell, over the product's session on the real ROMs, on
// the real clock, offscreen (the library's WindowFixture). Once per process:
// a temporary home and settings folder (nothing of the user's is read or
// written) and a ROM folder of its own with roms/'s files (with
// CALCU1403_QT_ROMS_MISSING it is empty). The file dialogs and the browser
// are replaced by recorders.
namespace qtfixture {

bool romsPresent();
bool pc1360RomsPresent();   // the PC-1360's too
bool romsMissingRun();   // CALCU1403_QT_ROMS_MISSING is set

struct Fixture : calcu::qt6::testing::WindowFixture<MainWindow> {
    // `startupModel`: [startup] model of the run.
    explicit Fixture(const char* startupModel = "PC-1403H", bool started = true);

    // The display as the session's `display` topic has it, read with the
    // ROM's glyphs: its rows and the indicators that are on.
    calcu::harness::DisplayText display();
    bool displayShows(const std::string& text);   // a row holds `text`
};

} // namespace qtfixture
