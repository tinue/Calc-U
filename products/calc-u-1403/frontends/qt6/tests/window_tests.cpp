// CalcU1403QtTests: the Qt6 window of Calc-U-1403 put together from the
// shell, on the real ROMs, offscreen. The display is read through the
// session's `display` topic with the ROM's glyphs, not from pixels.
#include "QtFixture.hpp"
#include "TestHarness.hpp"

#include "AppPaths.hpp"
#include "Chrome1403.hpp"
#include "qt6/DotMatrixLcd.hpp"
#include "qt6/FaceplateView.hpp"
#include "qt6/PanelArea.hpp"
#include "qt6/Shell.hpp"
#include "qt6/ShellSettingsDialog.hpp"
#include "shell/MenuModel.hpp"
#include "shell/ObjectNames.hpp"
#include "typing/TypingTopics.hpp"

#include <QAction>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QDropEvent>
#include <QFile>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QTemporaryDir>
#include <QToolButton>
#include <QUrl>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using qtfixture::Fixture;
using qtfixture::romsMissingRun;
using qtfixture::romsPresent;
namespace names = calcu::shell::names;

namespace {

#define SKIP_UNLESS_WINDOW()                                                        \
    SKIP_UNLESS(romsPresent(), "no ROMs in roms/ (roms/fetch_roms.sh)");           \
    SKIP_UNLESS(!romsMissingRun(), "the ROMs-missing run has its own case only")

void click(QWidget* w, QPoint at, bool down) {
    QMouseEvent e(down ? QEvent::MouseButtonPress : QEvent::MouseButtonRelease, QPointF(at), w->mapToGlobal(QPointF(at)),
                  Qt::LeftButton, down ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(w, &e);
}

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

// Writes the screenshot `name`.png into $CALCU1403_QT_SHOTS (the pictures
// for a review; nothing without it).
void shot(Fixture& f, const char* name) {
    const char* dir = std::getenv("CALCU1403_QT_SHOTS");
    if (!dir) return;
    f.run(100);
    f.w().grab().save(QDir(QString::fromLocal8Bit(dir)).filePath(QString::fromLatin1(name) + QStringLiteral(".png")));
}

} // namespace

// ── The window ──────────────────────────────────────────────────────────

TEST(window_opens_on_the_pc1403h) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    CHECK_EQ(f.model(), std::string("PC-1403H"));
    CHECK(f.w().faceplate()->isVisible() && f.w().lcd()->isVisible());
    CHECK(!f.w().shell().romsMissingView()->isVisible());
    CHECK(f.find<QWidget>(names::kControlBar)->isVisible());
    CHECK(f.w().windowTitle() == QStringLiteral("Calc-U-1403"));
    CHECK(f.w().faceplate()->art() == QStringLiteral(":/faceplates/pc1403h.png"));
}

// The picker lists both models, each with its faceplate.
TEST(model_picker_lists_both_models) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    auto* picker = f.find<QComboBox>(names::kBarModel);
    CHECK(picker != nullptr);
    if (!picker) return;
    CHECK_EQ(picker->count(), 2);
    CHECK(picker->count() == 2 && picker->itemText(0) == QStringLiteral("1403H") &&
          picker->itemText(1) == QStringLiteral("1403"));
}

// [startup] model PC-1403: the PC-1403 starts on its own art, without a
// notice; switching to the PC-1403H changes the art.
TEST(startup_pc1403_shows_its_faceplate) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1403");
    CHECK_EQ(f.model(), std::string("PC-1403"));
    CHECK(f.waitFor([&] { return f.w().faceplate()->art() == QStringLiteral(":/faceplates/pc1403.png"); }, 5000));
    CHECK(!f.find<QMessageBox>(names::kNotice) || !f.find<QMessageBox>(names::kNotice)->isVisible());
    shot(f, "window-pc1403");
    auto* picker = f.find<QComboBox>(names::kBarModel);
    CHECK(picker != nullptr);
    if (!picker) return;
    emit picker->activated(0);   // as a pick in the list
    CHECK(f.waitFor([&] { return f.model() == "PC-1403H"; }, 5000));
    CHECK(f.waitFor([&] { return f.w().faceplate()->art() == QStringLiteral(":/faceplates/pc1403h.png"); }, 5000));
}

// ── The keys ────────────────────────────────────────────────────────────

// A cold boot asks MEMORY ALL CLEAR O.K.?; ENTER on the faceplate answers it
// and the calculator mode shows 0. with CAL.
TEST(key_clicks_reach_the_machine) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    f.command("cold-boot");
    CHECK(f.waitFor([&] { return f.displayShows("MEMORY ALL CLEAR O.K.?"); }, 10000));
    shot(f, "landscape-cold-boot");
    pressKey(f, "enter");
    CHECK(f.waitFor([&] { return !f.displayShows("MEMORY") && f.displayShows("0.") && indicatorOn(f, "CAL"); }, 10000));
    // DRG turns DEG to RAD (PC-1403-Ref PC-140x/PC-140x-Display.md): SHIFT,
    // then the key under DRG (the dot).
    // The ROM takes the next key once it has finished with ENTER's.
    f.run(1000);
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
    pressKey(f, "shift");   // SHIFT stays lit until the next key
    CHECK(f.waitFor([&] { return indicatorOn(f, "SHIFT"); }, 5000));
    shot(f, "landscape-indicators");
}

// The POWER switch: a click on it draws its OFF overlay, presses no key, and
// the machine, waiting for a key, powers down (the display goes off); a
// second click sets it ON again: the art as it is, and the machine wakes.
TEST(power_switch_click) {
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

// A host Shift tapped on its own is one press of SHIFT: the SHIFT symbol
// lights, and the faceplate flashes the key (the press is too short for the
// held keys). Shift held with a key is only a modifier.
TEST(shift_tap_latches_shift) {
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
TEST(held_key_is_drawn) {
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
// it; no panel area (Calc-U-1403 has no panel).
TEST(view_landscape) {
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

// Upright: with no panel to show the faceplate stays, as large as the
// window allows: narrow (a phone's width, below the chrome's
// faceplateUsableWidth) and wide (at least that width).
TEST(view_upright_keeps_the_faceplate) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    const double usable = c1403::chrome1403().sizes.faceplateUsableWidth;
    calcu::qt6::FaceplateView* face = f.w().faceplate();
    f.w().resize(393, 852);
    f.run(150);
    CHECK(face->isVisible() && f.find<QWidget>(names::kControlBar)->isVisible());
    CHECK(face->artWidth() >= 393 - 20 && face->artWidth() < usable);
    CHECK(!f.w().panelsShown());
    shot(f, "upright-narrow");
    f.w().resize(700, 1000);
    f.run(150);
    CHECK(face->isVisible() && face->artWidth() >= usable);
    CHECK(!f.w().panelsShown());
}

// No control moves because another comes or goes: the bar and its
// controls stay where they are while an operation runs (the controls
// disabled) and after it.
TEST(bar_does_not_move) {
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

// ── Settings, Help ──────────────────────────────────────────────────────

TEST(settings_opens) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    f.action(calcu::shell::actions::kSettings)->trigger();
    f.run(50);
    auto* d = f.w().shell().settingsDialog();
    CHECK(d && d->isVisible());
    if (d) d->close();
}

TEST(help_is_disabled_with_its_reason) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    QAction* help = f.action(calcu::shell::actions::kHelp);
    CHECK(help != nullptr);
    if (!help) return;
    CHECK(!help->isEnabled());
    CHECK(help->toolTip() == QString::fromLatin1(calcu::shell::kNoHelpYet));
}

// ── Opening files ───────────────────────────────────────────────────────

// A .pc1403h dropped onto the window loads: its build cold boots, its key
// answers MEMORY ALL CLEAR O.K.?.
TEST(drop_preset_onto_the_window) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("answer.pc1403h"));
    QFile file(path);
    CHECK(file.open(QIODevice::WriteOnly));
    file.write("format-version: 2\nmodel: PC-1403H\npreset-name: Answer\nkeys:\n  - key: enter\n");
    file.close();
    CHECK(f.waitFor([&] { return f.displayShows("MEMORY ALL CLEAR O.K.?"); }, 10000));
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(path)});
    QDragEnterEvent enter(QPointF(100, 100), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&f.w(), &enter);
    CHECK(enter.isAccepted());
    QDropEvent drop(QPointF(100, 100), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&f.w(), &drop);
    CHECK(f.waitFor([&] { return !f.displayShows("MEMORY") && indicatorOn(f, "CAL"); }, 20000));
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

// The window and the LCD alone into $CALCU1403_QT_SHOTS.
void lcdShot(Fixture& f, const char* name) {
    const char* dir = std::getenv("CALCU1403_QT_SHOTS");
    if (!dir) return;
    shot(f, name);
    f.w().lcd()->grab().save(QDir(QString::fromLocal8Bit(dir)).filePath(QString::fromLatin1(name) + QStringLiteral("-lcd.png")));
}

} // namespace

// At the prompt the text is drawn at full strength and BUSY has cleared;
// while `5 WAIT 0 / 10 FOR I=1 TO 100 / 20 PRINT I / 30 NEXT I` runs, the ROM
// keeps DIS low but for moments (PC-1403-Ref PC-140x/PC-140x-Display.md,
// Turning the display on and off), and through the display's glass BUSY is
// full and the number at a few percent in every frame.
TEST(lcd_draws_the_duty_while_a_program_prints) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    using calcu::sessions::Value;
    CHECK(f.waitFor([&] { return f.displayShows("MEMORY ALL CLEAR O.K.?"); }, 10000));
    pressKey(f, "enter");
    CHECK(f.waitFor([&] { return f.displayShows("0."); }, 10000));
    f.run(1000);   // the ROM takes the next key once it has finished with ENTER's
    pressKey(f, "basic");   // CAL -> RUN -> PRO
    CHECK(f.waitFor([&] { return indicatorOn(f, "RUN"); }, 5000));
    pressKey(f, "basic");
    CHECK(f.waitFor([&] { return indicatorOn(f, "PRO"); }, 5000));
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

// ── ROMs missing ────────────────────────────────────────────────────────

// An empty ROM folder: the ROM view in place of the calculator names the
// PC-1403H and the PC-1403 and their five files; the app runs on.
TEST(roms_missing_in_window) {
    SKIP_UNLESS(romsMissingRun(), "run by CalcU1403QtTests.romsMissing");
    Fixture f("PC-1403H", /*started=*/false);
    f.run(500);
    QWidget* missing = f.w().shell().romsMissingView();
    CHECK(missing && missing->isVisible());
    CHECK(!f.w().faceplate()->isVisible());
    CHECK(!f.find<QWidget>(names::kControlBar)->isVisible());
    auto* label = qobject_cast<QLabel*>(missing);
    CHECK(label != nullptr);
    if (!label) return;
    for (const char* file : {"PC1403-INTROM.bin", "PC1403-BANK08.bin", "PC1403-BANK09.bin", "PC1403-BANK0A.bin",
                             "PC1403-BANK0B.bin"})
        CHECK(label->text().contains(QString::fromLatin1(file)));
    // The models the window draws, its lines left-aligned.
    CHECK(label->text().startsWith(QStringLiteral("Calc-U-1403 cannot start: no model has all its ROM files.\n\n"
                                                  "The PC-1403H and the PC-1403 need:\n  PC1403-INTROM.bin  missing\n")));
    CHECK(label->alignment() & Qt::AlignLeft);
    if (const char* dir = std::getenv("CALCU1403_QT_SHOTS")) {
        QFile out(QDir(QString::fromLocal8Bit(dir)).filePath(QStringLiteral("roms-missing.txt")));
        if (out.open(QIODevice::WriteOnly)) out.write(label->text().toUtf8());
    }
    shot(f, "roms-missing");
    CHECK(f.w().isVisible());
}
