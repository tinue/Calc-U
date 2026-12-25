// Each faceplate table (app/Faceplate1403Layout: the PC-1403H's and PC-1403's,
// the PC-1401's and PC-1402's, the PC-1421's, the PC-1460's, the PC-1360's, the PC-1350's, the PC-1350J's) speaks the core's vocabulary of
// its models: its keys are Sc61860Keyboard's, its indicator boxes Sc61860Lcd's
// indicators (each top-row one with a caption, a mode bar without), its dot
// grid the LCD's geometry.

#include <algorithm>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include "Board/Sc61860Keyboard.hpp"
#include "Board/Sc61860Lcd.hpp"
#include "Faceplate1403Layout.hpp"
#include "Machine/Pc140xMachine.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"

namespace {

struct Group {
    const calcu::shell::FaceplateLayout& layout;
    const c1403::faceplate::Lcd& lcd;
    const c1403::Sc61860Keyboard::Matrix& keys;
    const c1403::Sc61860Lcd::Panel& panel;
    std::size_t keyCount;   // with BRK
    const char* overlay;
    // The PC-1360 has a SHIFT key on either side, both on the core's `shift`.
    std::size_t shiftWells = 1;
    // Indicators the core drives that the glass does not show (the PC-1360's
    // DEG, RAD and GRAD; the PC-1350's printer and RESERVE marks).
    std::set<std::string> notOnGlass = {};
};

std::vector<Group> groups() {
    using namespace c1403;
    return {Group{faceplate::pc1403Layout(), faceplate::pc1403Lcd(), Sc61860Keyboard::pc1403(), Sc61860Lcd::pc1403(), 77,
                  "pc1403h-power-off.webp"},
            Group{faceplate::pc1401Layout(), faceplate::pc1401Lcd(), Sc61860Keyboard::pc1401(), Sc61860Lcd::pc1401(), 76,
                  "pc1401-power-off.webp"},
            Group{faceplate::pc1421Layout(), faceplate::pc1421Lcd(), Sc61860Keyboard::pc1421(), Sc61860Lcd::pc1421(), 76,
                  "pc1421-power-off.webp"},
            Group{faceplate::pc1460Layout(), faceplate::pc1460Lcd(), Sc61860Keyboard::pc1460(), Sc61860Lcd::pc1403(), 78,
                  "pc1460-power-off.webp"},
            Group{faceplate::pc1360Layout(), faceplate::pc1360Lcd(), Sc61860Keyboard::pc1360(), Sc61860Lcd::pc1360(), 61,
                  "pc1360-power-off.webp", 2, {"DEG", "RAD", "GRAD"}},
            Group{faceplate::pc1350Layout(), faceplate::pc1350Lcd(), Sc61860Keyboard::pc1350(), Sc61860Lcd::pc1350(), 61,
                  "pc1350-power-off.webp", 2, {"PRINT", "RSV", "KANA"}},
            Group{faceplate::pc1350jLayout(), faceplate::pc1350jLcd(), Sc61860Keyboard::pc1350(), Sc61860Lcd::pc1350(), 61,
                  "pc1350jp-power-off.webp", 2, {"PRINT", "RSV"}},
            Group{faceplate::pc1261Layout(), faceplate::pc1261Lcd(), Sc61860Keyboard::pc1261(), Sc61860Lcd::pc1261(), 56,
                  "pc1261-off.webp", 1, {"RSV", "PRO", "RUN"}}};   // the slide switch shows its mode
}

template <class R> bool inside(const R& r, double w, double h) {
    return r.x >= 0 && r.y >= 0 && r.w > 0 && r.h > 0 && r.x + r.w <= w && r.y + r.h <= h;
}

} // namespace

TEST(faceplate1403_keys_are_the_core_keys) {
    for (const Group& gr : groups()) {
        const auto& lay = gr.layout;
        std::set<std::string> rects;
        std::size_t shifts = 0;
        for (std::size_t i = 0; i < lay.keyCount; ++i) {
            const auto& k = lay.keys[i];
            if (std::string(k.name) == "shift") ++shifts;
            else CHECK(rects.insert(k.name).second);   // one rect per key
            rects.insert(k.name);
            CHECK(inside(k, lay.imageWidth, lay.imageHeight));
        }
        CHECK_EQ(shifts, gr.shiftWells);
        const std::set<std::string> core = c1403::test::coreKeys(gr.keys);
        // The slide switch's positions and its MODE are keys without a well.
        const auto onSlide = [&gr](const std::string& n) {
            return !gr.keys.positions.empty() &&
                   (n == c1403::Sc61860Keyboard::kMode ||
                    std::any_of(gr.keys.positions.begin(), gr.keys.positions.end(), [&n](const auto& p) { return n == p.name; }));
        };
        CHECK_EQ(core.size(), gr.keyCount);
        for (const std::string& n : core)
            if (!rects.count(n) && !onSlide(n)) CHECK_EQ(n, std::string("a key with a rect"));
        for (const std::string& n : rects)
            if (!core.count(n)) CHECK_EQ(n, std::string("a core key id"));
        // The switch is the machine's control, not a key; the art shows it ON (the slide: at RUN).
        CHECK_EQ(lay.switchCount, std::size_t{1});
        if (lay.switchCount != 1) continue;
        const auto& power = lay.switches[0];
        const bool slide = !gr.keys.positions.empty();
        CHECK_EQ(std::string(power.name), std::string(slide ? c1403::Pc140xMachine::kSlideSwitch : c1403::Pc140xMachine::kPowerSwitch));
        CHECK(!rects.count(power.name));
        CHECK(!core.count(power.name));
        CHECK(inside(power, lay.imageWidth, lay.imageHeight));
        CHECK(calcu::shell::overlayAt(power, slide ? "run" : "on") == nullptr);
        const char* off = calcu::shell::overlayAt(power, "off");
        CHECK(off && std::string(off) == gr.overlay);
        // The machine's own controls: `power`, and the slide with the art's positions.
        const auto controls = c1403::Pc140xMachine::controls(gr.keys);
        CHECK_EQ(controls.size(), std::size_t{slide ? 2u : 1u});
        CHECK(controls[0].id.value == c1403::Pc140xMachine::kPowerSwitch &&
              controls[0].form == calcu::machine::ControlForm::Switch);
        if (!slide || controls.size() != 2) continue;
        CHECK(controls[1].id.value == power.name && controls[1].form == calcu::machine::ControlForm::Slide);
        std::vector<std::string> drawn;
        for (std::size_t p = 0; p < power.positionCount; ++p) drawn.emplace_back(power.positions[p].position);
        CHECK(drawn == controls[1].positions);
        CHECK((drawn == std::vector<std::string>{"off", "run", "pro", "rsv"}));
    }
}

TEST(faceplate1403_indicator_boxes_are_the_core_indicators) {
    for (const Group& gr : groups()) {
        const auto& lay = gr.layout;
        const auto& lcd = gr.lcd;
        std::set<std::string> boxes;
        for (std::size_t i = 0; i < lcd.indicatorCount; ++i) {
            const auto& s = lcd.indicators[i];
            CHECK(boxes.insert(s.name).second);
            CHECK(inside(s, lay.imageWidth, lay.imageHeight));
            // The bars are 11.4 high, the captions' boxes 19.5 (PC-1403) or 21.5 (PC-1401).
            CHECK(std::string(s.caption).empty() == (s.h < 15));
        }
        std::set<std::string> core;
        for (const auto& ind : c1403::Sc61860Lcd::descriptor(gr.panel).indicators) core.insert(ind.name);
        for (const std::string& n : core)
            if (!boxes.count(n) && !gr.notOnGlass.count(n)) CHECK_EQ(n, std::string("an indicator with a box"));
        for (const std::string& n : boxes)
            if (!core.count(n)) CHECK_EQ(n, std::string("a core indicator name"));
    }
}

TEST(faceplate1403_dot_grid_is_the_lcd) {
    for (const Group& gr : groups()) {
        const auto& lay = gr.layout;
        const auto descriptor = c1403::Sc61860Lcd::descriptor(gr.panel);
        const auto* g = std::get_if<calcu::machine::DotMatrixGeometry>(&descriptor.geometry);
        CHECK(g != nullptr);
        if (!g) continue;
        const auto& d = gr.lcd.dots;
        if (!g->cells) {
            // One grid of the frame's dots: a single cell.
            CHECK_EQ(d.cells, 1);
            CHECK_EQ(d.cellColumns, g->width);
            CHECK_EQ(d.cellRows, g->height);
            const double right = d.x0 + (d.cellColumns - 1) * d.pitchX + d.dotW;
            const double bottom = d.y0 + (d.cellRows - 1) * d.pitchY + d.dotH;
            CHECK(d.x0 >= lay.lcdRect.x && right <= lay.lcdRect.x + lay.lcdRect.w);
            CHECK(d.y0 >= lay.lcdRect.y && bottom <= lay.lcdRect.y + lay.lcdRect.h);
            continue;
        }
        CHECK_EQ(d.cells, g->cells->columns);
        CHECK_EQ(d.lines, g->cells->rows);
        CHECK(d.lines == 1 || d.lineStride > d.cellRows);
        CHECK_EQ(d.cellColumns, g->cells->cellWidth);
        CHECK_EQ(d.cellRows, g->cells->cellHeight);
        CHECK(d.cellStride > d.cellColumns);
        // The last dot of the last cell lies inside the LCD rectangle.
        const double right = d.x0 + ((d.cells - 1) * d.cellStride + d.cellColumns - 1) * d.pitchX + d.dotW;
        const double bottom = d.y0 + ((d.lines - 1) * d.lineStride + d.cellRows - 1) * d.pitchY + d.dotH;
        CHECK(d.x0 >= lay.lcdRect.x && right <= lay.lcdRect.x + lay.lcdRect.w);
        CHECK(d.y0 >= lay.lcdRect.y && bottom <= lay.lcdRect.y + lay.lcdRect.h);
    }
}
