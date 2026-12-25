// The window on the SC61860 models, on the real ROMs, offscreen. The display
// is read through the session's `display` topic with the ROM's glyphs, not
// from pixels.
#include "../../../tests/EveryModel.hpp"
#include "QtFixture.hpp"
#include "app/Settings.hpp"
#include "TestHarness.hpp"

#include "AppPaths.hpp"
#include "Program/ProgramMemory.hpp"
#include "app/Families.hpp"
#include "app/SharpChrome.hpp"
#include "app/SharpControlRules.hpp"
#include "app/SharpShellProduct.hpp"
#include "Machine/Catalogue1403.hpp"
#include "media/HostDrive.hpp"
#include "qt6/DotMatrixLcd.hpp"
#include "qt6/FaceplateView.hpp"
#include "qt6/PanelArea.hpp"
#include "qt6/PaperPanel.hpp"
#include "qt6/Shell.hpp"
#include "qt6/ShellSettingsDialog.hpp"
#include "shell/MenuModel.hpp"
#include "shell/ObjectNames.hpp"
#include "typing/TypingTopics.hpp"

#include <QAction>
#include <QClipboard>
#include "qt6/ModelPicker.hpp"
#include <QComboBox>
#include <QMenu>
#include <QCoreApplication>
#include <QApplication>
#include <QGuiApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QSlider>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QTemporaryDir>
#include <QToolButton>
#include <QUrl>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

using Fixture = qtfixture::Sc61860Fixture;
using calcu::qt6::testing::click;
using calcu::qt6::testing::dropFile;
using calcu::qt6::testing::onNextModal;
using qtfixture::romsMissingRun;
using qtfixture::sc61860RomsPresent;
namespace names = calcu::shell::names;

namespace {

#define SKIP_UNLESS_WINDOW()                                                        \
    SKIP_UNLESS(sc61860RomsPresent(), "no PC-1403H ROMs in roms/ (roms/fetch_roms.sh)"); \
    SKIP_UNLESS(!romsMissingRun(), "the ROMs-missing run has its own case only")

// A press of the faceplate's key `name` with the pointer, held `ms`.
void pressKey(Fixture& f, const char* name, int ms = 120) {
    calcu::qt6::FaceplateView* face = f.w().faceplate();
    const QPoint c = face->keyCentre(QString::fromLatin1(name));
    click(face, c, true);
    f.run(ms);
    click(face, c, false);
    f.run(50);
}

bool indicatorOn(Fixture& f, const std::string& name) {
    for (const auto& [n, b] : f.display().indicators)
        if (n == name) return true;
    return false;
}

// Where the bar's controls lie, in the window.
std::vector<QRect> barPlaces(Fixture& f) {
    std::vector<QRect> out;
    auto* bar = f.find<QWidget>(names::kControlBar);
    out.push_back(QRect(bar->mapTo(&f.w(), QPoint()), bar->size()));
    for (const char* n : {names::kBarModel, names::kBarMore})
        if (auto* w = f.find<QWidget>(n)) out.push_back(QRect(w->mapTo(&f.w(), QPoint()), w->size()));
    return out;
}

// A pick in the model picker's list, in the second level where it is there.
void pickModel(Fixture& f, const char* model) {
    auto* picker = f.find<calcu::qt6::ModelPicker>(names::kBarModel);
    CHECK(picker != nullptr);
    if (!picker) return;
    picker->showPopup();
    auto* a = picker->list()->findChild<QAction*>(QString("bar-model-") + model);
    CHECK(a != nullptr);
    picker->hidePopup();
    if (a) a->trigger();
}

// The window as `name`.png, its animations at rest (shoot).
void shot(Fixture& f, const char* name) {
    if (!std::getenv("CALCU1600_QT_SHOTS")) return;
    f.run(100);
    qtfixture::shoot(&f.w(), name);
}

} // namespace

// ── The window ──────────────────────────────────────────────────────────

TEST(sc61860_window_opens_on_the_pc1403h) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    CHECK_EQ(f.model(), std::string("PC-1403H"));
    CHECK(f.w().faceplate()->isVisible() && f.w().faceplate()->lcd()->isVisible());
    CHECK(!f.w().shell().romsMissingView()->isVisible());
    CHECK(f.find<QWidget>(names::kControlBar)->isVisible());
    CHECK(f.w().windowTitle() == QStringLiteral("Calc-U-1600"));
    CHECK(f.w().faceplate()->art() == QStringLiteral(":/faceplates/pc1403h.webp"));
}

// Every model's art, its switches' overlays and its glass's segments load:
// WebP is read by a plugin of Qt's Image Formats module, and without it the
// app would start without a faceplate. Needs no ROMs.
TEST(faceplate_art_loads) {
    const QString folder = QStringLiteral(":/faceplates/");
    for (const cu1600::test::EveryModel& m : cu1600::test::kEveryModel) {
        const calcu::machine::ModelId model{m.id};
        const auto& layout = cu1600::faceplateLayout(model);
        const QImage art(folder + QString::fromLatin1(cu1600::faceplateArt(model)));
        CHECK_EQ(art.width(), int(layout.imageWidth));
        CHECK_EQ(art.height(), int(layout.imageHeight));
        for (int i = 0; i < int(layout.switchCount); ++i) {
            const auto& s = layout.switches[i];
            for (std::size_t p = 0; p < s.positionCount; ++p) {
                if (!s.positions[p].overlay) continue;   // as the art shows it
                const QImage overlay(folder + QString::fromUtf8(s.positions[p].overlay));
                CHECK_EQ(overlay.width(), int(s.w));
                CHECK_EQ(overlay.height(), int(s.h));
            }
        }
        const std::string& segments = cu1600::lcdLayout(model).art;
        CHECK(segments.empty() || !QImage(folder + QString::fromStdString(segments)).isNull());
    }
}

// The picker lists every model, each with its faceplate, by group.
TEST(sc61860_model_picker_lists_every_model) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    auto* picker = f.find<calcu::qt6::ModelPicker>(names::kBarModel);
    CHECK(picker != nullptr);
    if (!picker) return;
    picker->showPopup();
    QStringList models;
    for (QAction* a : picker->list()->actions()) {
        models << a->text();
        if (a->menu())
            for (QAction* m : a->menu()->actions()) models << "  " + m->text();
    }
    picker->hidePopup();
    // A group by its default model, with its models in a menu where there are several.
    QStringList want;
    for (const auto& group : cu1600::test::everyGroup()) {
        want << QString::fromStdString(cu1600::settingsDecl().defaultOf(group));
        if (group.size() > 1)
            for (const std::string& m : group) want << QString::fromStdString("  " + m);
    }
    CHECK(models == want);
}

// [startup] model PC-1403: the PC-1403 starts on its own art, without a
// notice; switching to the PC-1403H or the PC-1402 changes the art.
TEST(sc61860_startup_pc1403_shows_its_faceplate) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1403");
    CHECK_EQ(f.model(), std::string("PC-1403"));
    CHECK(f.waitFor([&] { return f.w().faceplate()->art() == QStringLiteral(":/faceplates/pc1403.webp"); }, 5000));
    CHECK(!f.find<QMessageBox>(names::kNotice) || !f.find<QMessageBox>(names::kNotice)->isVisible());
    shot(f, "window-pc1403");
    pickModel(f, "PC-1403H");
    CHECK(f.waitFor([&] { return f.model() == "PC-1403H"; }, 5000));
    CHECK(f.waitFor([&] { return f.w().faceplate()->art() == QStringLiteral(":/faceplates/pc1403h.webp"); }, 5000));
    pickModel(f, "PC-1402");
    CHECK(f.waitFor([&] { return f.model() == "PC-1402"; }, 5000));
    CHECK(f.waitFor([&] { return f.w().faceplate()->art() == QStringLiteral(":/faceplates/pc1402.webp"); }, 5000));
    shot(f, "window-pc1402");
}

// A switch from one family to the other takes the window with it: the art,
// the bar's places, Module YAML and Copy Screen (disabled with their reasons
// on an SC61860 model), and back. One model of each kind of board.
TEST(sc61860_and_pc1600_in_turn) {
    SKIP_UNLESS_WINDOW();
    SKIP_UNLESS(qtfixture::romsPresent() && qtfixture::pc1360RomsPresent(), "no PC-1600 or PC-1360 ROMs in roms/");
    Fixture f("PC-1600");
    const auto slot = [&](const char* place) { return f.find<QWidget>(names::barSlot(place)); };
    const auto yaml = [&] { return f.find<QPushButton>("debugpanel.module-yaml"); };
    const auto copy = [&] { return f.action(calcu::shell::actions::kCopyScreen); };
    struct Step { const char* model; const char* art; bool twoSlots, sc61860; };
    for (const Step& s : {Step{"PC-1600", "pc1600.webp", true, false}, Step{"PC-1403H", "pc1403h.webp", false, true},
                          Step{"PC-1360", "pc1360.webp", true, true}, Step{"PC-1261", "pc1261.webp", false, true}, Step{"PC-1350", "pc1350.webp", false, true},
                          Step{"PC-1401", "pc1401.webp", false, true}, Step{"PC-1500A", "pc1500A.webp", false, false}}) {
        if (f.model() != s.model)
            CHECK(f.command("model", calcu::sessions::Value::object({{"name", s.model}})).done);
        CHECK_EQ(f.model(), std::string(s.model));
        CHECK(f.waitFor([&] { return f.w().faceplate()->art() == QStringLiteral(":/faceplates/") + s.art; }, 5000));
        f.run(100);
        CHECK_EQ(slot("slot-2") != nullptr, s.twoSlots);
        CHECK(yaml() && yaml()->isEnabled() == !s.sc61860);
        CHECK(copy() && copy()->isEnabled() == !s.sc61860);
        if (s.sc61860) {
            CHECK(yaml() && yaml()->toolTip() == QString::fromLatin1(cu1600::kNoModules));
            CHECK(copy() && copy()->toolTip() == QString::fromLatin1(cu1600::kNoScreenSize));
        }
        shot(f, (std::string("family-") + s.model).c_str());
    }
}

// ── The keys ────────────────────────────────────────────────────────────

// A cold boot asks MEMORY ALL CLEAR O.K.?; ENTER on the faceplate answers it
// and the calculator mode shows 0. with CAL.
TEST(sc61860_key_clicks_reach_the_machine) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    f.command("cold-boot");
    CHECK(f.waitFor([&] { return f.displayShows("MEMORY ALL CLEAR O.K.?"); }, 10000));
    shot(f, "landscape-cold-boot");
    pressKey(f, "enter");
    CHECK(f.waitFor([&] { return !f.displayShows("MEMORY") && f.displayShows("0.") && indicatorOn(f, "CAL"); }, 10000));
    // DRG turns DEG to RAD (PC-1403-Ref PC-140x/PC-140x-Display.md): SHIFT,
    // then the key under DRG (the dot).
    // A faceplate key with nothing before it goes down at once: the ROM
    // takes it once it has finished with ENTER's.
    CHECK(f.command("wait-idle").done);
    pressKey(f, "shift");
    pressKey(f, "dot");
    CHECK(f.waitFor([&] { return indicatorOn(f, "RAD"); }, 5000));
    // 5 M+: M (memory not zero), then an open parenthesis.
    pressKey(f, "5");
    pressKey(f, "mplus");
    CHECK(f.waitFor([&] { return indicatorOn(f, "M"); }, 5000));
    pressKey(f, "lpar");
    CHECK(f.waitFor([&] { return indicatorOn(f, "("); }, 5000));
    shot(f, "landscape-cal-indicators");
    pressKey(f, "basic");   // BASIC: RUN
    CHECK(f.waitFor([&] { return indicatorOn(f, "RUN"); }, 5000));
    CHECK(f.command("wait-idle").done);   // the mode change done
    pressKey(f, "shift");   // SHIFT stays lit until the next key
    CHECK(f.waitFor([&] { return indicatorOn(f, "SHIFT"); }, 5000));
    shot(f, "landscape-indicators");
}

// A model chosen in More's Model submenu and in the menu bar's. The submenu
// is still in its own event when the entry's signal returns, and Qt 6.4 reads
// it then: the rebuild of the menus must not have deleted it.
TEST(sc61860_model_switch_by_the_menus_keeps_the_open_menu) {
    SKIP_UNLESS_WINDOW();
    SKIP_UNLESS(qtfixture::romsPresent() && qtfixture::pc1360RomsPresent(), "no PC-1600 or PC-1360 ROMs in roms/");
    qtfixture::Fixture f("PC-1600");
    const auto choose = [&](QAction* choice, const char* model) {
        CHECK(choice != nullptr);
        if (!choice) return;
        const QPointer<QObject> submenu = choice->parent();
        choice->trigger();
        CHECK(submenu);
        CHECK(f.waitFor([&] { return f.model() == model && !f.busy(); }, 30000));
        f.run(50);
    };
    choose(f.find<QAction>(names::moreItem("model-PC-1360")), "PC-1360");
    CHECK(f.w().faceplate()->art() == QStringLiteral(":/faceplates/pc1360.webp"));
    choose(f.action("model-PC-1600"), "PC-1600");
}

// After a switch to the PC-1360 a click hits the PC-1360's keys, not those
// of the model the window opened with: Q types Q. Its bundled startup preset
// (set here: the tests' settings start without one) has put in a RAM card and
// answered the ROM's question.
TEST(sc61860_key_clicks_follow_a_model_switch) {
    SKIP_UNLESS_WINDOW();
    SKIP_UNLESS(qtfixture::pc1360RomsPresent(), "no PC-1360 ROMs in roms/ (roms/fetch_roms.sh)");
    Fixture f;
    AppPaths::folders().file().set("preset", "PC-1360", "examples:pc1360/startup/default-pc1360.pc1360");
    pickModel(f, "PC-1360");
    CHECK(f.waitFor([&] { return f.model() == "PC-1360"; }, 5000));
    CHECK(f.waitFor([&] { return f.displayShows("RUN MODE"); }, 10000));
    CHECK(f.command("wait-idle").done);   // the switch and its preset done: keys go in
    pressKey(f, "q");
    CHECK(f.waitFor([&] { return f.displayShows("Q"); }, 5000));   // the cursor after it blinks
    shot(f, "window-pc1360");
    AppPaths::folders().file().set("preset", "PC-1360", "");   // the settings are every test's
}

// The POWER switch: a click on it draws its OFF overlay, presses no key, and
// the machine, waiting for a key, powers down (the display goes off); a
// second click sets it ON again: the art as it is, and the machine wakes.
TEST(sc61860_power_switch_click) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    f.command("cold-boot");
    CHECK(f.waitFor([&] { return f.displayShows("MEMORY ALL CLEAR O.K.?"); }, 10000));
    pressKey(f, "enter");
    CHECK(f.waitFor([&] { return !f.displayShows("MEMORY") && f.displayShows("0."); }, 10000));
    calcu::qt6::FaceplateView* face = f.w().faceplate();
    const QPoint c = face->switchCentre(QStringLiteral("power"));
    CHECK(c.x() >= 0 && !face->overlayShown("power"));
    const QPoint slider = c - QPoint(0, face->height() / 40);   // the slider's place at ON
    const QRgb on = face->grab().toImage().pixel(slider);
    click(face, c, true);
    CHECK(face->shownKeys().empty());
    click(face, c, false);
    CHECK(f.waitFor([&] { return face->overlayShown("power"); }, 5000));
    CHECK(face->grab().toImage().pixel(slider) != on);
    CHECK(f.waitFor([&] { return !f.display().on; }, 5000));
    shot(f, "landscape-power-off");
    click(face, c, true);
    click(face, c, false);
    CHECK(f.waitFor([&] { return !face->overlayShown("power"); }, 5000));
    CHECK(face->grab().toImage().pixel(slider) == on);
    CHECK(f.waitFor([&] { return f.display().on && f.displayShows("0."); }, 5000));
}

// The PC-1261's slide switch: each click moves it one position on, turning at
// its ends, and draws that position's overlay; the keys of its positions
// move the drawn slide too.
TEST(sc61860_slide_switch_click) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    pickModel(f, "PC-1261");
    CHECK(f.waitFor([&] { return f.model() == "PC-1261" && indicatorOn(f, "RUN"); }, 10000));
    CHECK(f.command("wait-idle").done);
    calcu::qt6::FaceplateView* face = f.w().faceplate();
    const QPoint c = face->switchCentre(QStringLiteral("slide"));
    CHECK(c.x() >= 0 && !face->overlayShown("slide"));
    const QImage run = face->grab().toImage();
    const auto step = [&] {
        click(face, c, true);
        click(face, c, false);
    };
    step();
    CHECK(f.waitFor([&] { return indicatorOn(f, "PRO") && face->overlayShown("slide"); }, 5000));
    CHECK(face->shownKeys().empty());
    shot(f, "window-pc1261-pro");
    step();
    CHECK(f.waitFor([&] { return indicatorOn(f, "RSV"); }, 5000));
    step();
    CHECK(f.waitFor([&] { return indicatorOn(f, "PRO"); }, 5000));
    step();
    CHECK(f.waitFor([&] { return indicatorOn(f, "RUN") && !face->overlayShown("slide"); }, 5000));
    CHECK(face->grab().toImage().pixel(c) == run.pixel(c));
    step();
    CHECK(f.waitFor([&] { return !f.display().on && face->overlayShown("slide"); }, 5000));
    step();
    CHECK(f.waitFor([&] { return f.display().on && indicatorOn(f, "RUN") && !face->overlayShown("slide"); }, 5000));
    CHECK(f.command("run-step", calcu::sessions::Value::object({{"verb", "switch"}, {"value", "slide pro"}})).done);
    CHECK(f.waitFor([&] { return indicatorOn(f, "PRO") && face->overlayShown("slide"); }, 5000));
}

// A host Shift tapped on its own is one press of SHIFT: the SHIFT symbol
// lights, and the faceplate flashes the key (the press is too short for the
// held keys). Shift held with a key is only a modifier.
TEST(sc61860_shift_tap_latches_shift) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    f.command("cold-boot");
    CHECK(f.waitFor([&] { return f.displayShows("MEMORY ALL CLEAR O.K.?"); }, 10000));
    pressKey(f, "enter");
    CHECK(f.waitFor([&] { return !f.displayShows("MEMORY") && indicatorOn(f, "CAL"); }, 10000));
    calcu::qt6::FaceplateView* face = f.w().faceplate();
    const auto flashed = [face] {
        const auto k = face->shownKeys();
        return std::find(k.begin(), k.end(), std::string("shift")) != k.end();
    };
    const auto tap = [&] {
        QKeyEvent down(QEvent::KeyPress, Qt::Key_Shift, Qt::ShiftModifier);
        QKeyEvent up(QEvent::KeyRelease, Qt::Key_Shift, Qt::NoModifier);
        QCoreApplication::sendEvent(&f.w(), &down);
        QCoreApplication::sendEvent(&f.w(), &up);
    };
    CHECK(!indicatorOn(f, "SHIFT"));
    // Shift as a modifier: a Shift-click is no tap.
    QKeyEvent shiftDown(QEvent::KeyPress, Qt::Key_Shift, Qt::ShiftModifier);
    QKeyEvent shiftUp(QEvent::KeyRelease, Qt::Key_Shift, Qt::NoModifier);
    QCoreApplication::sendEvent(&f.w(), &shiftDown);
    click(&f.w(), QPoint(1, 1), true);
    click(&f.w(), QPoint(1, 1), false);
    QCoreApplication::sendEvent(&f.w(), &shiftUp);
    CHECK(!flashed());
    // The ROM may still be busy with ENTER's key and drop a press: a tap
    // that did not light SHIFT is tapped again.
    bool lit = false;
    for (int i = 0; i < 5 && !lit; ++i) {
        tap();
        CHECK(flashed());
        lit = f.waitFor([&] { return indicatorOn(f, "SHIFT"); }, 2000);
    }
    CHECK(lit);
    CHECK(f.waitFor([&] { return !flashed(); }, 1000));
}

// A key held under the pointer is drawn pressed until it comes up.
TEST(sc61860_held_key_is_drawn) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    calcu::qt6::FaceplateView* face = f.w().faceplate();
    const QPoint c = face->keyCentre(QStringLiteral("enter"));
    CHECK(c.x() > 0);
    click(face, c, true);
    CHECK(f.waitFor([&] { return face->shownKeys() == std::vector<std::string>{"enter"}; }, 2000));
    click(face, c, false);
    CHECK(f.waitFor([&] { return face->shownKeys().empty(); }, 2000));
}

// ── The views ───────────────────────────────────────────────────────────

// Landscape, the natural orientation: the whole faceplate, the bar below
// it; no room left for the panels (the paper) below.
TEST(sc61860_view_landscape) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    f.w().resize(1200, 700);
    f.run(100);
    QWidget* face = f.w().faceplate();
    QWidget* bar = f.find<QWidget>(names::kControlBar);
    CHECK(face->isVisible() && bar->isVisible());
    CHECK(face->geometry().bottom() < bar->geometry().top());
    CHECK(!f.w().panelsShown());
}

// Upright on a desktop: the faceplate stays, as large as the window
// allows, narrow (a phone's width, below the chrome's
// faceplateUsableWidth) and wide (at least that width); the paper below it.
TEST(sc61860_view_upright_keeps_the_faceplate) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    const double usable = cu1600::sharpChrome().sizes.faceplateUsableWidth;
    calcu::qt6::FaceplateView* face = f.w().faceplate();
    f.w().resize(393, 852);
    f.run(150);
    CHECK(face->isVisible() && f.find<QWidget>(names::kControlBar)->isVisible());
    CHECK(face->artWidth() >= 393 - 20 && face->artWidth() < usable);
    CHECK(f.w().panelsShown());
    shot(f, "upright-narrow");
    f.w().resize(700, 1000);
    f.run(150);
    CHECK(face->isVisible() && face->artWidth() >= usable);
    CHECK(f.w().panelsShown());
}

// No control moves because another comes or goes: the bar and its
// controls stay where they are while an operation runs (the controls
// disabled) and after it.
TEST(sc61860_bar_does_not_move) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    f.run(100);
    const std::vector<QRect> before = barPlaces(f);
    CHECK_EQ(before.size(), std::size_t{3});
    bool same = true;
    f.w().host().send(calcu::sessions::CommandName{"cold-boot"}, {});
    for (int i = 0; i < 20; ++i) {
        f.run(10);
        same = same && barPlaces(f) == before;
    }
    f.waitFor([&] { return !f.busy(); }, 10000);
    f.run(100);
    CHECK(same && barPlaces(f) == before);
    // More at the bar's right edge.
    auto* bar = f.find<QWidget>(names::kControlBar);
    auto* more = f.find<QWidget>(names::kBarMore);
    CHECK(more && bar && more->mapTo(bar, QPoint()).x() + more->width() >= bar->width() - 12);
}

// ── The peripherals ─────────────────────────────────────────────────────

// File ▸ Host Drive… is there and enabled (a folder can be mounted); Unmount
// is disabled while no folder is mounted; the host drive has no bar control.
TEST(sc61860_host_drive_items) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    QAction* mount = f.action(calcu::media::kItemHostDrive);
    QAction* unmount = f.action(calcu::media::kItemUnmountHostDrive);
    CHECK(mount && mount->isEnabled());
    CHECK(unmount && !unmount->isEnabled());
    CHECK(!f.find<QWidget>(calcu::shell::names::barPlace("host-drive")));
}

// The CE-140F: on the bar as a place of its own; plugged in, the shell's
// disk controls for X: and Y: (picker, side, Name & Save, lamp), labelled by
// their letters.
TEST(sc61860_ce140f_on_the_bar) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    CHECK(f.find<QWidget>(calcu::shell::names::barPlace("disk-drive")) != nullptr);
    CHECK(!f.find<QWidget>("bar-media-floppy"));
    f.command("attach", calcu::sessions::Value::object({{"place", "disk-drive"}, {"peripheral", "CE-140F"}}));
    CHECK(f.waitFor([&] { return f.find<QWidget>("bar-media-floppy") && f.find<QWidget>("bar-media-floppy-y"); }, 5000));
    for (const char* p : {"floppy", "floppy-y"}) {
        const std::string place(p);
        CHECK(f.find<QWidget>("media-picker-" + place) && f.find<QWidget>("media-side-" + place) &&
              f.find<QWidget>("media-lamp-" + place) && f.find<QWidget>("media-save-" + place));
    }
    auto* x = f.find<QWidget>("bar-media-floppy");
    auto* label = x ? x->findChild<QLabel*>() : nullptr;
    CHECK(label && label->text() == QStringLiteral("X:"));
}

// The CE-126P brings its cassette onto the bar (picker, Name & Save, the
// tape counter); unplugged, the cassette goes with it.
TEST(sc61860_ce126p_cassette_on_the_bar) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    CHECK(!f.find<QWidget>("bar-media-cassette-recorder"));
    f.command("attach", calcu::sessions::Value::object({{"place", "printer"}, {"peripheral", "CE-126P"}}));
    CHECK(f.waitFor([&] { return f.find<QWidget>("bar-media-cassette-recorder") != nullptr; }, 5000));
    CHECK(f.find<QWidget>("media-picker-cassette") && f.find<QWidget>("media-save-cassette"));
    auto* counter = f.find<QLabel>("media-counter-tape");
    CHECK(counter && counter->text() == QStringLiteral("0:00"));
    auto* bar = f.find<QWidget>("bar-media-cassette-recorder");
    auto* label = bar ? bar->findChild<QLabel*>() : nullptr;
    CHECK(label && label->text() == QStringLiteral("Cassette:"));
    f.command("detach", calcu::sessions::Value::object({{"place", "printer"}}));
    CHECK(f.waitFor([&] { return !f.find<QWidget>("bar-media-cassette-recorder"); }, 5000));
}

// The CE-140F with the host drive: the folder is Y:, so the CE-140F's Y:
// control is disabled with the reason; X: stays; Unmount frees Y: again.
TEST(sc61860_ce140f_y_while_the_host_drive_is_y) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    QTemporaryDir folder;
    f.command("attach", calcu::sessions::Value::object({{"place", "disk-drive"}, {"peripheral", "CE-140F"}}));
    const auto y = [&] { return f.find<QWidget>("bar-media-floppy-y"); };
    CHECK(f.waitFor([&] { return y() && y()->isEnabled(); }, 5000));
    f.command(calcu::media::kMountHostDriveCommand.value,
              calcu::sessions::Value::object({{"dir", folder.path().toStdString()}}));
    CHECK(f.waitFor([&] { return y() && !y()->isEnabled(); }, 5000));
    CHECK(y() && y()->toolTip() == QString::fromLatin1(c1403::kYIsTheHostDrive));
    auto* x = f.find<QWidget>("bar-media-floppy");
    CHECK(x && x->isEnabled());
    f.command(calcu::media::kMountHostDriveCommand.value, calcu::sessions::Value::object({{"dir", ""}}));
    CHECK(f.waitFor([&] { return y() && y()->isEnabled(); }, 5000));
}

// The panel row: the INSPECTOR first, the paper beside it, at 2:1. The
// INSPECTOR's pills come with the machine's views: Pointers, Memory ▾,
// Dump ▾, then Clear; a view is the session's `inspector-view`.
TEST(sc61860_inspector_beside_the_paper) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    f.w().resize(1200, 1000);
    f.run(100);
    CHECK(f.w().panelsShown());
    QWidget* inspector = f.find<QWidget>("debugpanel");
    QWidget* paper = f.w().shell().panelArea()->panel("paper");
    CHECK(inspector && paper && inspector->isVisible() && paper->isVisible());
    if (!inspector || !paper) return;
    CHECK(inspector->x() < paper->x());
    CHECK(inspector->width() > paper->width());
    auto* output = f.find<QPlainTextEdit>("debugpanel-output");
    CHECK(output && output->toPlainText().isEmpty());
    QPushButton* pointers = nullptr;
    auto* memory = f.find<QPushButton>("debugpanel.memory");
    auto* dump = f.find<QPushButton>("debugpanel.dump");
    auto* clear = f.find<QPushButton>("debugpanel.clear");
    CHECK(memory && dump && clear);
    if (!memory || !dump || !clear) return;
    CHECK(f.waitFor([&] {
        pointers = f.find<QPushButton>("debugpanel.pointers");
        return pointers && pointers->isVisible() && memory->isVisible() && dump->isVisible();
    }, 5000));
    if (!pointers) return;
    CHECK(pointers->x() < memory->x() && memory->x() < dump->x() && dump->x() < clear->x());
    emit memory->menu()->aboutToShow();
    QStringList titles;
    for (QAction* a : memory->menu()->actions()) titles << a->text();
    CHECK(titles == QStringList({"Inventory", "SC61860 View", "BASIC Area"}));
    emit dump->menu()->aboutToShow();
    CHECK(dump->menu()->actions().size() == 6);
    CHECK(!clear->isEnabled());
    pointers->click();
    CHECK(output && output->toPlainText().startsWith(QStringLiteral("── Pointers ──")));
    CHECK(clear->isEnabled());
    clear->click();
    CHECK(output && output->toPlainText().isEmpty() && !clear->isEnabled());
}

// The CE-126P: its place on the paper panel; plugged in, it owns the paper,
// FEED a held button on the paper's row, the view control there (a text
// layer); LPRINT puts its line on the paper, in the text view as typed.
TEST(sc61860_ce126p_on_the_paper_panel) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    f.w().resize(1200, 1000);
    f.run(100);
    CHECK(f.w().panelsShown());
    auto* panel = qobject_cast<calcu::qt6::PaperPanel*>(f.w().shell().panelArea()->panel("paper"));
    CHECK(panel != nullptr);
    if (!panel) return;
    auto* place = f.find<QToolButton>(names::barPlace("printer"));
    CHECK(place != nullptr && panel->isAncestorOf(place));
    if (!place) return;
    place->click();
    CHECK(f.waitFor([&] { return panel->ownerName() == "CE-126P"; }, 5000));
    CHECK(f.waitFor([&] { return panel->findChild<QToolButton*>("paper-control-FEED") != nullptr; }, 2000));
    auto* feed = panel->findChild<QToolButton*>("paper-control-FEED");
    CHECK(feed && !feed->isCheckable() && feed->text() == QStringLiteral("FEED"));
    auto* view = panel->findChild<QToolButton*>("paper-view-toggle");
    CHECK(view != nullptr && view->isVisible());
    if (!f.waitFor([&] { return f.displayShows("MEMORY ALL CLEAR O.K.?"); }, 10000)) return;
    pressKey(f, "enter");
    CHECK(f.waitFor([&] { return f.displayShows("0."); }, 10000));
    f.run(1000);
    pressKey(f, "basic");
    CHECK(f.waitFor([&] { return indicatorOn(f, "RUN"); }, 5000));
    f.run(1500);   // the ROM takes the next key once it has finished with the mode's
    CHECK(f.command("type", calcu::sessions::Value::object({{"text", "LPRINT \"HELLO\""}})).done);
    CHECK(f.waitFor([&] { return !panel->paperEmpty(); }, 10000));
    shot(f, "paper-printed");
    panel->showText(true);
    auto* text = panel->findChild<QPlainTextEdit*>("paper-text");
    CHECK(text != nullptr);
    if (text) CHECK(f.waitFor([&] { return text->toPlainText().contains(QStringLiteral("HELLO")); }, 5000));
    // Copy: the picture and the text in one clipboard entry (offscreen: the application's clipboard).
    QGuiApplication::clipboard()->clear();
    auto* copy = panel->findChild<QToolButton*>("paper-copy");
    CHECK(copy && copy->isEnabled());
    if (copy) copy->click();
    CHECK(f.waitFor([&] {
        const QMimeData* d = QGuiApplication::clipboard()->mimeData();
        return d && d->hasImage() && d->text().contains(QStringLiteral("HELLO"));
    }, 5000));
    place = f.find<QToolButton>(names::barPlace("printer"));   // made anew with the printer in
    CHECK(place != nullptr);
    if (place) place->click();   // out again: the paper stays, under its name dimmed
    CHECK(f.waitFor([&] { return !panel->ownerConnected(); }, 5000));
    CHECK(panel->ownerName() == "CE-126P" && !panel->paperEmpty());
    CHECK(panel->findChild<QToolButton*>("paper-control-FEED") == nullptr || !panel->findChild<QToolButton*>("paper-control-FEED")->isVisible());
}

// ── Opening files ───────────────────────────────────────────────────────

// A .pc1403h dropped onto the window loads: its build cold boots, its key
// answers MEMORY ALL CLEAR O.K.?.
TEST(sc61860_drop_preset_onto_the_window) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("answer.pc1403h"));
    QFile file(path);
    CHECK(file.open(QIODevice::WriteOnly));
    file.write("format-version: 2\nmodel: PC-1403H\npreset-name: Answer\nkeys:\n  - key: enter\n");
    file.close();
    CHECK(f.waitFor([&] { return f.displayShows("MEMORY ALL CLEAR O.K.?"); }, 10000));
    CHECK(dropFile(f.w(), path));
    CHECK(f.waitFor([&] { return !f.displayShows("MEMORY") && indicatorOn(f, "CAL"); }, 20000));
}

// ── Loading programs ────────────────────────────────────────────────────

namespace {

const std::string kFixtures = std::string(CALCU1600_DIR) + "/sc61860/tests/fixtures/pc1403/";

// MEMORY ALL CLEAR answered, then BASIC twice: CAL -> RUN -> PRO.
bool intoPro(Fixture& f) {
    if (!f.waitFor([&] { return f.displayShows("MEMORY ALL CLEAR O.K.?"); }, 10000)) return false;
    pressKey(f, "enter");
    if (!f.waitFor([&] { return f.displayShows("0."); }, 10000)) return false;
    f.run(1000);   // the ROM takes the next key once it has finished with ENTER's
    pressKey(f, "basic");
    if (!f.waitFor([&] { return indicatorOn(f, "RUN"); }, 5000)) return false;
    if (!f.command("wait-idle").done) return false;   // the mode change done: RUN lights before it ends
    pressKey(f, "basic");
    return f.waitFor([&] { return indicatorOn(f, "PRO"); }, 5000);
}

// The byte at `address` as the CPU sees it, through the loaders' capability.
int peekByte(Fixture& f, std::uint16_t address) {
    calcu::machine::Machine* m = f.w().controller()->session().machineSession().machine();
    const auto* memory = m ? calcu::machine::first<c1403::ProgramMemory>(*m) : nullptr;
    return memory ? memory->peek(address) : -1;
}

} // namespace

// A .bas dropped onto the window loads at once; LIST in PRO mode shows its
// first line, on both models.
TEST(sc61860_drop_basic_program_then_list) {
    SKIP_UNLESS_WINDOW();
    for (const char* model : {"PC-1403H", "PC-1403"}) {
        Fixture f(model);
        CHECK(intoPro(f));
        CHECK(dropFile(f.w(), QString::fromStdString(kFixtures + "program.bas")));
        f.run(500);
        const auto r = f.command("type", calcu::sessions::Value::object({{"text", "LIST"}}));
        CHECK(r.done);
        CHECK(f.waitFor([&] { return f.displayShows("10:\"A\":CLEAR"); }, 5000));
        if (!f.displayShows("10:\"A\":CLEAR"))
            for (const auto& row : f.display().rows) std::fprintf(stderr, "  %s: %s\n", model, row.c_str());
    }
}

// File ▸ Load Program… starts in Settings' programs folder, the one it last
// loaded from; the file goes to the flow its content decides.
TEST(sc61860_load_program_starts_in_its_folder) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    CHECK(intoPro(f));
    f.action(calcu::shell::actions::kLoadProgram)->trigger();
    CHECK(f.fileAsks.size() == 1);
    if (f.fileAsks.size() != 1) return;
    CHECK(f.fileAsks[0] == "Load Program" &&
          f.fileFilters[0].startsWith(QStringLiteral("Programs (*.bas *.bbin *.tap *.img *.wav *.bin *.asm)")));
    f.fileAnswer = QString::fromStdString(kFixtures + "program.bas");
    f.action(calcu::shell::actions::kLoadProgram)->trigger();
    f.run(300);
    CHECK(QApplication::activeModalWidget() == nullptr);
    CHECK_EQ(peekByte(f, 0x8031), 0x00);   // line 10 after the start marker
    CHECK_EQ(peekByte(f, 0x8032), 10);
    f.fileAnswer.clear();
    f.action(calcu::shell::actions::kLoadProgram)->trigger();
    CHECK(f.fileStarts.back().endsWith(QStringLiteral("sc61860/tests/fixtures/pc1403")));
}

// Load Program… of headerless code asks its address: &8030 is RAM on
// the PC-1403H and the code loads there, what went where and how to keep
// and start it then in the INSPECTOR; on the PC-1403 it is not, and the
// dialog says so and does not load.
TEST(sc61860_load_machine_code_asks_the_address) {
    SKIP_UNLESS_WINDOW();
    for (const char* model : {"PC-1403H", "PC-1403"}) {
        const bool fits = std::string(model) == "PC-1403H";
        Fixture f(model);
        CHECK(f.waitFor([&] { return f.displayShows("MEMORY ALL CLEAR O.K.?"); }, 10000));
        pressKey(f, "enter");   // the BASIC pointers set, for the advice
        f.fileAnswer = QString::fromStdString(kFixtures + "store5a.bin");
        QString hint;
        bool asked = false, loadEnabled = false;
        onNextModal([&](QWidget* m) {
            auto* d = qobject_cast<QDialog*>(m);
            auto* field = m ? m->findChild<QLineEdit*>() : nullptr;
            if (!d || !field) return;
            asked = true;
            field->setText(QStringLiteral("&8030"));
            for (auto* label : m->findChildren<QLabel*>())
                if (label->text().contains(QStringLiteral("&8030"))) hint = label->text();
            auto* box = m->findChild<QDialogButtonBox*>();
            loadEnabled = box && box->button(QDialogButtonBox::Ok)->isEnabled();
            if (!loadEnabled) {
                d->reject();
                return;
            }
            d->accept();
        });
        const int before = peekByte(f, 0x8030);
        f.action(calcu::shell::actions::kLoadProgram)->trigger();
        f.run(300);
        CHECK(QApplication::activeModalWidget() == nullptr);
        CHECK(asked);
        CHECK_EQ(loadEnabled, fits);
        if (fits) {
            auto* output = f.find<QPlainTextEdit>("debugpanel-output");
            const QString told = output ? output->toPlainText() : QString();
            CHECK(told.contains(QStringLiteral("store5a.bin: Loaded 7 bytes at &8030")) &&
                  told.contains(QStringLiteral("POKE &FF01,&37,&80")) && told.contains(QStringLiteral("CALL &8030")));
            CHECK(hint == QStringLiteral("Goes to &8030-&8036."));
            CHECK_EQ(peekByte(f, 0x8030), 0x10);   // LIDP &E100
            CHECK_EQ(peekByte(f, 0x8036), 0x37);   // RTN
        } else {
            CHECK(hint == QStringLiteral("The code (&8030-&8036) does not fit into the RAM (&E000-&FFFF)."));
            CHECK_EQ(peekByte(f, 0x8030), before);   // nothing written
        }
    }
}

// ── The display's duty ──────────────────────────────────────────────────

namespace {

// The display as the window draws it: the `display` topic's output.
const calcu::machine::DisplayOutput& drawn(Fixture& f) { return *f.w().host().display(); }

float indicatorBrightness(const calcu::machine::DisplayOutput& o, const std::string& name) {
    for (const auto& i : o.indicators)
        if (i.name == name) return i.brightness.value_or(-1.0f);
    return -1.0f;
}

// The brightest dot, and the dimmest of the dots lit at the reading (2 when none is).
std::pair<float, float> dotLight(const calcu::machine::DisplayOutput& o) {
    const auto& frame = std::get<calcu::machine::DotMatrixFrame>(o.frame);
    float most = 0, least = 2;
    for (std::size_t i = 0; i < frame.brightness.size(); ++i) {
        most = std::max(most, frame.brightness[i]);
        if (frame.dots[i]) least = std::min(least, frame.brightness[i]);
    }
    return {most, least};
}

// The window and the LCD alone into $CALCU1600_QT_SHOTS.
void lcdShot(Fixture& f, const char* name) {
    shot(f, name);
    qtfixture::shoot(f.w().faceplate()->lcd(), (std::string(name) + "-lcd").c_str());
}

} // namespace

// At the prompt the text is drawn at full strength and BUSY has cleared;
// while `5 WAIT 0 / 10 FOR I=1 TO 100 / 20 PRINT I / 30 NEXT I` runs, the ROM
// keeps DIS low but for moments (PC-1403-Ref PC-140x/PC-140x-Display.md,
// Turning the display on and off), and through the display's glass BUSY is
// full and the number at a few percent in every frame.
TEST(sc61860_lcd_draws_the_duty_while_a_program_prints) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    using calcu::sessions::Value;
    CHECK(intoPro(f));
    for (const char* line : {"5 WAIT 0", "10 FOR I=1 TO 100", "20 PRINT I", "30 NEXT I"}) {
        const auto r = f.command("type", Value::object({{"text", line}}));
        CHECK(r.done);
        if (!r.done) std::fprintf(stderr, "type %s: %s\n", line, r.reason.c_str());
        f.run(500);   // the ROM shows the line before it takes the next key
    }
    CHECK(f.displayShows("30:NEXT I"));
    pressKey(f, "basic");   // RUN mode
    CHECK(f.waitFor([&] { return indicatorOn(f, "RUN"); }, 5000));
    f.run(1500);
    CHECK_EQ(dotLight(drawn(f)).second, 1.0f);
    CHECK(indicatorBrightness(drawn(f), "BUSY") < 0.1f);
    lcdShot(f, "lcd-prompt");
    f.command("type", Value::object({{"text", "RUN"}}));
    f.run(1500);
    // The number's moment of 89 cycles in 22 800 is in one frame of five or
    // six only; through the glass it shows at a few percent in every frame.
    for (int i = 0; i < 6; ++i) {
        CHECK(indicatorBrightness(drawn(f), "BUSY") > 0.95f);
        const float most = dotLight(drawn(f)).first;
        CHECK(most > 0.01f && most < 0.06f);
        if (!(most > 0.01f && most < 0.06f)) std::fprintf(stderr, "the brightest dot at %.3f\n", most);
        f.run(100);
    }
    lcdShot(f, "lcd-running-wait0");
}

