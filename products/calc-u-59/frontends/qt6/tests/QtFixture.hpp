#pragma once
#include "MainWindow.hpp"
#include "qt6/tests/WindowFixture.hpp"

// The fixture of CalcU59QtTests (the library's WindowFixture, as
// Calc-U-1600's QtFixture): the real window of Calc-U-59, put together from
// the shell, over the product's session on the ROMs compiled in as the app
// has them, on the real clock, offscreen, with the HOME CTest gives it (no
// settings of the user's) and the product's examples/ as the bundled
// examples. The file and folder dialogs and the browser are replaced by
// recorders.
namespace qtfixture {

bool romsPresent();

struct Fixture : calcu::qt6::testing::WindowFixture<MainWindow> {
    // `model`: [startup] model before the start; `started`: wait for the
    // first control state and the end of the start.
    explicit Fixture(const char* model = "TI-59", bool started = true);

    EmulatorController& c();
};

} // namespace qtfixture
