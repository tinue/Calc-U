// The PC-1403H and PC-1403 faceplate table (app/Faceplate1403Layout) speaks the core's
// vocabulary: its keys are Keyboard1403's, its indicator boxes Lcd1403's
// indicators (each top-row one with a caption, a mode bar without), its dot
// grid the LCD's geometry.

#include <set>
#include <string>
#include <variant>

#include "Board1403/Lcd1403.hpp"
#include "Faceplate1403Layout.hpp"
#include "Machine/Pc140xMachine.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"

using c1403::faceplate::pc1403Layout;
using c1403::faceplate::pc1403Lcd;

namespace {

template <class R> bool inside(const R& r, double w, double h) {
    return r.x >= 0 && r.y >= 0 && r.w > 0 && r.h > 0 && r.x + r.w <= w && r.y + r.h <= h;
}

} // namespace

TEST(faceplate1403_keys_are_the_core_keys) {
    const auto& lay = pc1403Layout();
    std::set<std::string> rects;
    for (std::size_t i = 0; i < lay.keyCount; ++i) {
        const auto& k = lay.keys[i];
        CHECK(rects.insert(k.name).second);   // one rect per key
        CHECK(inside(k, lay.imageWidth, lay.imageHeight));
    }
    const std::set<std::string> core = c1403::test::coreKeys();
    CHECK_EQ(core.size(), std::size_t{77});
    for (const std::string& n : core)
        if (!rects.count(n)) CHECK_EQ(n, std::string("a key with a rect"));
    for (const std::string& n : rects)
        if (!core.count(n)) CHECK_EQ(n, std::string("a core key id"));
    // The power switch is the machine's control, not a key; the art shows it ON.
    CHECK_EQ(lay.switchCount, std::size_t{1});
    if (lay.switchCount != 1) return;
    const auto& power = lay.switches[0];
    CHECK_EQ(std::string(power.name), std::string(c1403::Pc140xMachine::kPowerSwitch));
    CHECK(!rects.count(power.name));
    CHECK(!core.count(power.name));
    CHECK(inside(power, lay.imageWidth, lay.imageHeight));
    CHECK(power.artOn);
    CHECK_EQ(std::string(power.overlay), std::string("pc1403h-power-off.png"));
    const auto controls = c1403::Pc140xMachine::controls();
    CHECK(controls.size() == 1 && controls[0].id.value == power.name &&
          controls[0].form == calcu::machine::ControlForm::Switch);
}

TEST(faceplate1403_indicator_boxes_are_the_core_indicators) {
    const auto& lay = pc1403Layout();
    const auto& lcd = pc1403Lcd();
    std::set<std::string> boxes;
    for (std::size_t i = 0; i < lcd.indicatorCount; ++i) {
        const auto& s = lcd.indicators[i];
        CHECK(boxes.insert(s.name).second);
        CHECK(inside(s, lay.imageWidth, lay.imageHeight));
        CHECK(std::string(s.caption).empty() == (s.h < 10));   // the bars are 7 high, the captions' boxes 20
    }
    std::set<std::string> core;
    for (const auto& ind : c1403::Lcd1403::descriptor(c1403::Lcd1403::pc1403()).indicators) core.insert(ind.name);
    for (const std::string& n : core)
        if (!boxes.count(n)) CHECK_EQ(n, std::string("an indicator with a box"));
    for (const std::string& n : boxes)
        if (!core.count(n)) CHECK_EQ(n, std::string("a core indicator name"));
    for (std::size_t i = 0; i < lcd.palette.invertedCount; ++i) CHECK(boxes.count(lcd.palette.inverted[i]));
}

TEST(faceplate1403_dot_grid_is_the_lcd) {
    const auto& lay = pc1403Layout();
    const auto descriptor = c1403::Lcd1403::descriptor(c1403::Lcd1403::pc1403());
    const auto* g = std::get_if<calcu::machine::DotMatrixGeometry>(&descriptor.geometry);
    CHECK(g != nullptr);
    if (!g || !g->cells) return;
    const auto& d = pc1403Lcd().dots;
    CHECK_EQ(d.cells, g->cells->columns * g->cells->rows);
    CHECK_EQ(d.cellColumns, g->cells->cellWidth);
    CHECK_EQ(d.cellRows, g->cells->cellHeight);
    CHECK(d.cellStride > d.cellColumns);
    // The last dot of the last cell lies inside the LCD rectangle.
    const double right = d.x0 + ((d.cells - 1) * d.cellStride + d.cellColumns - 1) * d.pitchX + d.dotW;
    const double bottom = d.y0 + (d.cellRows - 1) * d.pitchY + d.dotH;
    CHECK(d.x0 >= lay.lcdRect.x && right <= lay.lcdRect.x + lay.lcdRect.w);
    CHECK(d.y0 >= lay.lcdRect.y && bottom <= lay.lcdRect.y + lay.lcdRect.h);
}
