// The view rule (shell/View), the same cases under the same names in
// library/web/tests/shell_model.test.js. The faceplates are the products':
// the TI-59's tall one (2064 × 4075) with its column's margins and bar,
// the PC-1500's wide one (4000 × 1760) with its bar; a desktop window has
// the Web's menu bar above them.
#include "TestHarness.hpp"
#include "shell/Lamp.hpp"
#include "shell/TextFit.hpp"
#include "shell/View.hpp"

using namespace calcu;
using shell::ViewSide;

namespace {
constexpr double kMenu = 26;

shell::ViewInputs tall(double w, double h, bool mobile) {
    shell::ViewInputs in;
    in.width = w;
    in.height = h;
    in.faceplateAspect = 2064.0 / 4075.0;
    in.fixedWidth = 16;
    in.fixedHeight = 50 + 16 + (mobile ? 0 : kMenu);
    in.panelsMinWidth = 256;
    in.panelsMinHeight = 0;
    in.mobile = mobile;
    return in;
}

shell::ViewInputs wide(double w, double h, bool mobile) {
    shell::ViewInputs in;
    in.width = w;
    in.height = h;
    in.faceplateAspect = 4000.0 / 1760.0;
    in.fixedHeight = 40 + (mobile ? 0 : kMenu);
    in.panelsMinWidth = 0;
    in.panelsMinHeight = 200;
    in.mobile = mobile;
    in.faceplateUsableWidth = 600;
    return in;
}
} // namespace

// The table of the rule: TI-59 (tall faceplate).
TEST(view_tall_desktop_ordinary) {
    const auto v = shell::view(tall(1400, 900, false));
    CHECK(v.side == ViewSide::Beside);
    CHECK(v.panelsFit);
    CHECK(!v.panelsAlone);
}

TEST(view_tall_desktop_narrow) {
    const auto v = shell::view(tall(400, 900, false));
    CHECK(v.side == ViewSide::Below);
    CHECK(!v.panelsFit);   // no panels below: the pages
}

TEST(view_tall_phone_portrait) {
    const auto v = shell::view(tall(393, 852, true));
    CHECK(v.side == ViewSide::Below);
    CHECK(!v.panelsFit);
    CHECK(!v.panelsAlone);
}

TEST(view_tall_phone_landscape) {
    const auto v = shell::view(tall(852, 393, true));
    CHECK(v.side == ViewSide::Beside);
    CHECK(v.panelsFit);
}

// PC-1500/1600 (wide faceplate).
TEST(view_wide_desktop_ordinary) {
    const auto v = shell::view(wide(1400, 900, false));
    CHECK(v.side == ViewSide::Below);
    CHECK(v.panelsFit);
    CHECK(!v.panelsAlone);   // desktop: never the panels alone
}

TEST(view_wide_desktop_narrow) {
    const auto v = shell::view(wide(600, 900, false));
    CHECK(v.side == ViewSide::Below);
    CHECK(v.panelsFit);
}

TEST(view_wide_phone_portrait) {
    const auto v = shell::view(wide(393, 852, true));
    CHECK(v.side == ViewSide::Below);
    CHECK(v.panelsAlone);
}

// No panel to show (Calc-U-1403): a phone upright keeps the faceplate, as
// large as the window allows; the window is never empty.
TEST(view_wide_phone_portrait_no_panel) {
    auto in = wide(393, 852, true);
    in.panelsToShow = false;
    const auto v = shell::view(in);
    CHECK(v.side == ViewSide::Below);
    CHECK(!v.panelsAlone);
    CHECK_EQ(v.faceplateWidth, 393.0);
}

TEST(view_wide_phone_landscape) {
    const auto v = shell::view(wide(852, 393, true));
    CHECK(v.side == ViewSide::Beside);
    CHECK(!v.panelsFit);   // no panels beside: the calculator alone
    CHECK(!v.panelsAlone);
}

// A phone in landscape whose safe area narrows the window: the room is
// below, but only a sliver of it; the calculator stays.
TEST(view_wide_phone_landscape_safe_area) {
    const auto v = shell::view(wide(838, 440, true));
    CHECK(v.side == ViewSide::Below);
    CHECK(!v.panelsFit);
    CHECK(!v.panelsAlone);
}

// A tablet: in its natural orientation (landscape) the faceplate always
// shows, the panels in the room below it; upright the faceplate is wide
// enough to use, so it stays too, with the panels below.
TEST(view_wide_tablet_landscape) {
    const auto v = shell::view(wide(1366, 1024, true));
    CHECK(v.side == ViewSide::Below);
    CHECK(v.panelsFit);
    CHECK(!v.panelsAlone);
}

TEST(view_wide_tablet_portrait) {
    const auto v = shell::view(wide(1024, 1366, true));
    CHECK(v.side == ViewSide::Below);
    CHECK(v.panelsFit);
    CHECK(!v.panelsAlone);
}

// The TI-59 on a tablet turned to landscape: the faceplate with the
// panels beside it.
TEST(view_tall_tablet_landscape) {
    const auto v = shell::view(tall(1366, 1024, true));
    CHECK(v.side == ViewSide::Beside);
    CHECK(v.panelsFit);
}

// The faceplate fills the box less the fixed parts in one direction, its
// proportions kept; the room is what is left in the other.
TEST(view_faceplate_fitted) {
    shell::ViewInputs in;
    in.width = 1000;
    in.height = 540;
    in.faceplateAspect = 2;
    in.fixedWidth = 0;
    in.fixedHeight = 40;
    auto v = shell::view(in);
    CHECK_EQ(v.faceplateWidth, 1000.0);
    CHECK_EQ(v.faceplateHeight, 500.0);
    CHECK(v.side == ViewSide::Below);
    CHECK_EQ(v.room, 0.0);
    in.width = 1300;
    v = shell::view(in);
    CHECK(v.side == ViewSide::Beside);
    CHECK_EQ(v.faceplateWidth, 1000.0);
    CHECK_EQ(v.room, 300.0);
}

// A minimum of 0: no panels on that side, however much room.
TEST(view_no_panels_on_a_side) {
    shell::ViewInputs in;
    in.width = 4000;
    in.height = 500;
    in.faceplateAspect = 2;
    in.panelsMinWidth = 0;
    in.panelsMinHeight = 100;
    CHECK(!shell::view(in).panelsFit);
    in.panelsMinWidth = 100;
    CHECK(shell::view(in).panelsFit);
}

// The debugger beside the panels: beside the TI-59 where the room takes
// both and the window is high enough; below the PC-1500 across the
// window's width; never in the panels alone.
TEST(view_debugger_fits) {
    auto in = tall(1400, 900, false);
    in.debuggerMinWidth = 220;
    in.debuggerMinHeight = 560;
    CHECK(shell::view(in).debuggerFits);
    in.height = 500;   // too low
    CHECK(!shell::view(in).debuggerFits);
    in = tall(800, 900, false);   // room for the printer only
    in.debuggerMinWidth = 220;
    CHECK(shell::view(in).panelsFit);
    CHECK(!shell::view(in).debuggerFits);
    auto w = wide(1000, 900, false);
    w.debuggerMinWidth = 700;
    CHECK(shell::view(w).debuggerFits);
    w.width = 600;
    CHECK(!shell::view(w).debuggerFits);
    w = wide(393, 852, true);   // a phone upright, the panels alone
    w.debuggerMinWidth = 700;
    CHECK(shell::view(w).panelsAlone);
    CHECK(!shell::view(w).debuggerFits);
}

// The panels are the debugger alone (the paper in its own window): it
// fits where they do and the window is high enough, its width the panels'.
TEST(view_panels_are_the_debugger) {
    auto in = tall(800, 900, false);   // room for the printer only
    in.debuggerMinWidth = 220;
    in.debuggerMinHeight = 560;
    CHECK(!shell::view(in).debuggerFits);
    in.panelsAreDebugger = true;
    CHECK(shell::view(in).debuggerFits);
    in.height = 500;   // too low
    CHECK(shell::view(in).panelsFit);
    CHECK(!shell::view(in).debuggerFits);
    in = tall(600, 900, false);   // no room beside
    in.panelsAreDebugger = true;
    CHECK(!shell::view(in).panelsFit);
    CHECK(!shell::view(in).debuggerFits);
}

// The panel row of the wide faceplates: the paper beside the INSPECTOR
// where the debugger fits; narrower one of them; alone the paper only.
TEST(panel_row_by_view) {
    auto in = wide(1000, 900, false);
    in.debuggerMinWidth = 700;
    shell::PanelRow r = shell::panelRow(shell::view(in), {});
    CHECK(r.room && r.paper && r.inspector && !r.other);
    r = shell::panelRow(shell::view(in), {false, true, false});   // the paper in its own window
    CHECK(!r.paper && r.inspector);
    in = wide(600, 900, false);   // narrower than the debugger takes
    in.debuggerMinWidth = 700;
    r = shell::panelRow(shell::view(in), {});
    CHECK(r.room && !r.paper && r.inspector);
    r = shell::panelRow(shell::view(in), {true, false, false});   // a printer owns the paper
    CHECK(r.paper && !r.inspector);
    r = shell::panelRow(shell::view(in), {false, false, true});   // a product's own panel
    CHECK(!r.paper && r.other && !r.inspector);
    in = wide(393, 852, true);   // a phone upright: the panels alone
    in.debuggerMinWidth = 700;
    r = shell::panelRow(shell::view(in), {});
    CHECK(r.room && r.paper && !r.inspector);
    in = wide(1400, 500, false);   // no room below
    r = shell::panelRow(shell::view(in), {true, false, true});
    CHECK(!r.room && !r.any());
}

// A media place's lamp: lit while active and the hold's moment after.
TEST(lamp_hold_keeps_a_short_access_lit) {
    shell::LampHold h;
    CHECK(!h.lit(false, 0));
    CHECK(h.lit(true, 1000));
    CHECK(h.lit(false, 1000 + shell::kLampHoldMs - 1));
    CHECK(!h.lit(false, 1000 + shell::kLampHoldMs));
    CHECK(h.lit(true, 2000));
    CHECK(h.lit(true, 3000));   // lasting: lit throughout
    CHECK_EQ(h.offAt(), 3000 + shell::kLampHoldMs);
}

// Fixed-width text fitted to its width: today's size while it fits, smaller
// in whole pixels while it does not, never below 7 px.
TEST(text_fit_shrinks_to_the_room_within_its_bounds) {
    const auto mono = [](double perPx) { return [perPx](int px) { return px * perPx; }; };
    CHECK_EQ(shell::textFitLeast(11), 7);
    CHECK_EQ(shell::textFitLeast(14), 7);
    CHECK_EQ(shell::textFitLeast(6), 6);
    CHECK_EQ(shell::fitTextSize(14, 1000, mono(60)), 14);   // 840 px: fits
    CHECK_EQ(shell::fitTextSize(14, 840, mono(60)), 14);    // exactly
    CHECK_EQ(shell::fitTextSize(14, 720, mono(60)), 12);
    CHECK_EQ(shell::fitTextSize(14, 719, mono(60)), 11);
    CHECK_EQ(shell::fitTextSize(14, 300, mono(60)), 7);    // the least: it scrolls
    CHECK_EQ(shell::fitTextSize(11, 400, mono(60)), 7);
    // A size wider than its share (hinting) is passed over.
    const auto hinted = [](int px) { return px == 12 ? 730.0 : px * 60.0; };
    CHECK_EQ(shell::fitTextSize(14, 720, hinted), 11);
    CHECK_EQ(shell::fitTextSize(14, 0, mono(60)), 7);
    CHECK_EQ(shell::fitTextSize(14, 500, [](int) { return 0.0; }), 14);   // nothing shown
}
