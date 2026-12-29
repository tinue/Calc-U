// CalcU1600QtTests: the Qt6 window of Calc-U-1600 put together from the
// shell, on the real ROMs, offscreen. The Web cases of the same scenarios
// are in frontends/web/tests/shell.spec.js.
#include "media/HostDrive.hpp"
#include "../../../tests/EveryModel.hpp"
#include "QtFixture.hpp"
#include "app/Settings.hpp"
#include "TestHarness.hpp"

#include "AppPaths.hpp"
#include "AppSettings.hpp"
#include "Ce158PrinterWidget.hpp"
#include "qt6/DotMatrixLcd.hpp"
#include "qt6/InspectorPanel.hpp"
#include "qt6/FaceplateView.hpp"
#include "qt6/FileOpening.hpp"
#include "app/SharpShellProduct.hpp"
#include "app/SharpTopics.hpp"
#include "opening/StartFile.hpp"
#include "control/ControlState.hpp"
#include "qt6/PanelArea.hpp"
#include "qt6/Shell.hpp"
#include "qt6/ShellSettingsWindow.hpp"
#include "sessions/LibraryTopics.hpp"
#include "shell/Inputs.hpp"
#include "shell/ObjectNames.hpp"
#include "typing/TypingTopics.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QFileOpenEvent>
#include <QAbstractItemView>
#include <QLabel>
#include <QSlider>
#include <QSpinBox>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QToolButton>
#include <QMessageBox>
#include <QKeyEvent>
#include <algorithm>
#include <cmath>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>
#include <QUrl>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#ifdef CALCU_ATTACH
#include "app/HarnessProduct.hpp"
#include "screenshots/ShotRunner.hpp"
#include "screenshots/ShotScenario.hpp"
#endif

using calcu::qt6::testing::click;
using calcu::qt6::testing::dropFile;
using calcu::qt6::testing::onNextModal;
using qtfixture::Fixture;
using qtfixture::romsMissingRun;
using qtfixture::romsPresent;
using qtfixture::shoot;
namespace names = calcu::shell::names;
using calcu::sessions::Value;

namespace {

#define SKIP_UNLESS_WINDOW()                                                        \
    SKIP_UNLESS(romsPresent(), "no ROMs in roms/");                                 \
    SKIP_UNLESS(!romsMissingRun(), "the ROMs-missing run has its own case only")

QString text(QAction* a) {
    QString t = a->text();
    t.remove(QLatin1Char('&'));
    return t;
}

// The labels of a menu's items in order, separators as "-", submenus as "X ▸".
std::vector<std::string> labels(QMenu* m) {
    std::vector<std::string> out;
    if (!m) return out;
    for (QAction* a : m->actions()) {
        if (a->isSeparator()) out.push_back("-");
        else if (a->menu()) out.push_back(text(a).toStdString() + " ▸");
        else out.push_back(text(a).toStdString());
    }
    return out;
}

std::vector<std::string> menuTitles(QMenuBar* bar) {
    std::vector<std::string> out;
    for (QAction* a : bar->actions()) out.push_back(text(a).toStdString());
    return out;
}

void print(const char* what, const std::vector<std::string>& v) {
    std::fprintf(stderr, "  %s:", what);
    for (const auto& s : v) std::fprintf(stderr, " [%s]", s.c_str());
    std::fprintf(stderr, "\n");
}

bool checkList(const char* what, const std::vector<std::string>& got, const std::vector<std::string>& want) {
    if (got != want) {
        print(what, got);
        return false;
    }
    return true;
}

// The Machine menu's submenu labels (ROM menus).
std::vector<std::string> machineSubmenus(Fixture& f) {
    std::vector<std::string> out;
    for (const auto& l : labels(f.find<QMenu>(names::menu("machine"))))
        if (l.size() > 4 && l.substr(l.size() - 4) == " ▸") out.push_back(l);
    return out;
}

// Answers the next modal dialog (a QMessageBox: its first button; a
// QDialog: accept) once it shows; `shot`: its picture's name.
void answerNextModal(const char* shot = "") {
    onNextModal([shot](QWidget* m) {
        shoot(m, shot);
        if (auto* box = qobject_cast<QMessageBox*>(m)) {
            if (!box->buttons().isEmpty()) box->buttons().first()->click();
            else box->accept();
        } else if (auto* d = qobject_cast<QDialog*>(m)) {
            d->accept();
        }
    });
}

std::string barPlaceText(Fixture& f, const char* place) {
    if (auto* b = f.find<QToolButton>(names::barPlace(place))) return b->text().toStdString();
    if (auto* c = f.find<QComboBox>(names::barPlace(place))) {
        std::string out = "picker:";
        for (int i = 0; i < c->count(); ++i) out += (i ? "," : "") + c->itemText(i).toStdString();
        return out;
    }
    return "";
}

} // namespace

// ── The menus ───────────────────────────────────────────────────────────

TEST(qt_menus_in_family_order) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1500");
    CHECK(checkList("menus", menuTitles(f.w().menuBar()), {"File", "Edit", "Machine", "Help"}));
    CHECK(checkList("File", labels(f.find<QMenu>(names::menu("file"))),
                    {"Load Preset…", "Examples ▸", "Load Program…", "-",
                     "Host Drive…", "Unmount", "-", "Settings…", "Quit"}));
    CHECK(checkList("Edit", labels(f.find<QMenu>(names::menu("edit"))), {"Copy Screen", "Paste Text"}));
    CHECK(checkList("Machine", labels(f.find<QMenu>(names::menu("machine"))),
                    {"Model ▸", "ROM Revision ▸", "Peripherals ▸", "-", "Reset", "Cold boot", "Resume", "Trace", "Run Log ▸"}));
    CHECK(checkList("Run Log", labels(f.find<QMenu>(names::item(cu1600::kItemLogLevel))), {"Off", "Info (how presets run)", "Debug"}));
    CHECK(checkList("Help", labels(f.find<QMenu>(names::menu("help"))), {"Calc-U-1600 Help", "Show App Log", "About Calc-U-1600…"}));
    CHECK(checkList("ROM Revision", labels(f.find<QMenu>(names::item("variants-model"))), {"A01", "A03", "A04"}));
    CHECK(checkList("Peripherals", labels(f.find<QMenu>(names::item("peripherals"))), {"CE-150", "-", "CE-158"}));
    // Host Drive… with the PC-1500's module (its product entry); Resume while paused.
    CHECK(f.action(calcu::media::kItemHostDrive) && f.action(calcu::media::kItemHostDrive)->isEnabled());
    CHECK(f.action("resume") && !f.action("resume")->isEnabled());
    // The platform's places.
    CHECK(f.action("settings")->menuRole() == QAction::PreferencesRole);
    CHECK(f.action("about")->menuRole() == QAction::AboutRole);
    CHECK(f.action("quit")->menuRole() == QAction::QuitRole);
    // The PC-1600: ROM Version ▸, and CE-1600P ROM ▸ while it is plugged in.
    f.command("model", Value::object({{"name", "PC-1600"}}));
    f.run(100);
    CHECK(checkList("PC-1600 submenus", machineSubmenus(f), {"Model ▸", "ROM Version ▸", "Peripherals ▸", "Run Log ▸"}));
    CHECK(f.action(calcu::media::kItemHostDrive)->isEnabled());
    CHECK(!f.action(calcu::media::kItemUnmountHostDrive)->isEnabled());
    f.command("attach", Value::object({{"place", "printer"}, {"peripheral", "CE-1600P"}}));
    f.run(100);
    CHECK(checkList("PC-1600 + CE-1600P", machineSubmenus(f),
                    {"Model ▸", "ROM Version ▸", "CE-1600P ROM ▸", "Peripherals ▸", "Run Log ▸"}));
    CHECK(checkList("PC-1600 Peripherals", labels(f.find<QMenu>(names::item("peripherals"))),
                    {"CE-150", "CE-1600P", "-", "CE-158"}));
    // The PC-1500A: one ROM, no submenu.
    f.command("model", Value::object({{"name", "PC-1500A"}}));
    f.run(100);
    CHECK(checkList("PC-1500A submenus", machineSubmenus(f), {"Model ▸", "Peripherals ▸", "Run Log ▸"}));
}

// Machine ▸ Run Log ▸ sets the session's level and shows it checked;
// Trace is a toggle.
TEST(run_log_and_trace_in_machine_menu) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1500");
    QAction* info = f.action(cu1600::kItemLogInfo);
    QAction* trace = f.action(cu1600::kItemTrace);
    CHECK(info && trace && info->isCheckable() && trace->isCheckable() && !trace->isChecked());
    CHECK(f.action(cu1600::kItemLogOff) && f.action(cu1600::kItemLogOff)->isChecked());
    const auto level = [&] { return calcu::shell::read::text(f.w().host().value(calcu::sessions::kLogLevelTopic), "level"); };
    if (info) info->trigger();
    CHECK(f.waitFor([&] { return level() == "info"; }, 5000));
    CHECK(f.waitFor([&] { return f.action(cu1600::kItemLogInfo) && f.action(cu1600::kItemLogInfo)->isChecked(); }, 5000));
    if (QAction* off = f.action(cu1600::kItemLogOff)) off->trigger();
    CHECK(f.waitFor([&] { return level() == "off"; }, 5000));
}

TEST(copy_log_selection_while_inspector_text_selected) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    QAction* copy = f.action("copy-screen");
    CHECK(copy && text(copy) == "Copy Screen");
    auto* out = f.w().inspector()->findChild<QPlainTextEdit*>();
    CHECK(out != nullptr);
    if (!out || !copy) return;
    out->setPlainText(QStringLiteral("0000: 12 34"));
    out->selectAll();
    f.run(50);
    CHECK(text(copy) == "Copy Log Selection");
    copy->trigger();
    CHECK(f.clipboardText == QStringLiteral("0000: 12 34") && f.clipboardImage.isNull());
    QTextCursor c = out->textCursor();
    c.clearSelection();
    out->setTextCursor(c);
    f.run(50);
    CHECK(text(copy) == "Copy Screen");
}

// The INSPECTOR, the library's panel over the product's views: Pointers, the
// pill menus with the model's entries, Module YAML before Clear; a view is
// the session's `inspector-view`.
TEST(inspector_pills_and_views) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    QPushButton* pointers = nullptr;
    auto* memory = f.find<QPushButton>("debugpanel.memory");
    auto* dump = f.find<QPushButton>("debugpanel.dump");
    auto* yaml = f.find<QPushButton>("debugpanel.module-yaml");
    auto* clear = f.find<QPushButton>("debugpanel.clear");
    CHECK(memory && dump && yaml && clear);
    if (!memory || !dump || !yaml || !clear) return;
    // The view pills come with the machine's menu.
    CHECK(f.waitFor([&] {
        pointers = f.find<QPushButton>("debugpanel.pointers");
        return pointers && pointers->isVisible() && memory->isVisible() && dump->isVisible();
    }, 5000));
    if (!pointers) return;
    CHECK(pointers->x() < memory->x() && memory->x() < dump->x() && dump->x() < yaml->x() && yaml->x() < clear->x());
    emit memory->menu()->aboutToShow();
    CHECK(checkList("Memory", labels(memory->menu()), {"Inventory", "LH5801 View", "BASIC Area", "Physical RAM"}));
    emit dump->menu()->aboutToShow();
    CHECK(checkList("Dump", labels(dump->menu()), {"BASIC Area", "Machine-Language Area"}));
    pointers->click();
    auto* out = f.w().inspector()->findChild<QPlainTextEdit*>("debugpanel-output");
    CHECK(out && out->toPlainText().startsWith(QStringLiteral("── Pointers ──")));
    CHECK(clear->isEnabled());
    clear->click();
    CHECK(out && out->toPlainText().isEmpty() && !clear->isEnabled());
}

TEST(shortcuts_ctrl_o_r_shift_r) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1600");
    CHECK(f.action("load-preset")->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_O));
    CHECK(f.action("reset")->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_R));
    CHECK(f.action("cold-boot")->shortcut() == QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_R));
    CHECK(f.action("copy-screen")->shortcut() == QKeySequence(QKeySequence::Copy));
    CHECK(f.action("paste-text")->shortcut() == QKeySequence(QKeySequence::Paste));
    // Paste Text types the clipboard's text (the fake's).
    f.action("paste-text")->trigger();
    CHECK(f.waitFor([&] {
        LcdText t;
        return f.w().controller()->lcdText(&t) && t.text().find("10 PRINT 1") != std::string::npos;
    }, 5000));
}

// ── The bar per model ───────────────────────────────────────────────────

TEST(bar_pc1500_pc1500a) {
    SKIP_UNLESS_WINDOW();
    for (const char* model : {"PC-1500", "PC-1500A"}) {
        Fixture f(model);
        auto* bar = f.find<QWidget>(names::kControlBar);
        CHECK(bar && bar->isVisible());
        auto* m = f.find<QComboBox>(names::kBarModel);
        CHECK(m && m->currentText().toStdString() == model);   // the running model
        CHECK(f.find<QWidget>(names::barSlot("slot-1")) && !f.find<QWidget>(names::barSlot("slot-2")));
        CHECK(f.find<QWidget>("media-picker-slot-1") && f.find<QWidget>("media-save-slot-1"));
        CHECK_EQ(barPlaceText(f, "printer"), std::string("CE-150"));
        CHECK_EQ(barPlaceText(f, "interface"), std::string("CE-158"));
        CHECK(!f.find<QWidget>(names::barPlace("bus-rom")) && !f.find<QWidget>(names::barPlace("host-drive")));
        CHECK(!f.find<QWidget>("bar-media-floppy"));   // no CE-1600F: no disk control
        CHECK(!f.find<QWidget>("media-picker-cassette"));
        // The CE-150: the button pressed, the tape controls with its cassette.
        f.find<QToolButton>(names::barPlace("printer"))->click();
        CHECK(f.waitFor([&] { return f.find<QWidget>("media-picker-cassette") != nullptr; }, 15000));
        CHECK(f.find<QToolButton>(names::barPlace("printer"))->isChecked());
    }
}

TEST(bar_pc1600) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1600");
    auto* slot1 = f.find<QWidget>(names::barSlot("slot-1"));
    auto* slot2 = f.find<QWidget>(names::barSlot("slot-2"));
    CHECK(slot1 && slot2);
    if (slot1 && slot2) {
        CHECK(slot1->findChild<QLabel*>() && slot1->findChild<QLabel*>()->text() == "1:");
        CHECK(slot2->findChild<QLabel*>() && slot2->findChild<QLabel*>()->text() == "2:");
    }
    CHECK_EQ(barPlaceText(f, "printer"), std::string("picker:No printer,CE-150,CE-1600P"));
    CHECK_EQ(barPlaceText(f, "interface"), std::string("CE-158"));
    CHECK(!f.find<QWidget>(names::barPlace("host-drive")));
    // No disk control without the CE-1600P.
    CHECK(!f.find<QWidget>("bar-media-floppy"));
    // The CE-1600P: the tape's controls with its cassette, the disk's after
    // them (the shell's disk control, lamp and side included).
    f.command("attach", Value::object({{"place", "printer"}, {"peripheral", "CE-1600P"}}));
    QWidget* disk = nullptr;
    CHECK(f.waitFor([&] {
        disk = f.find<QWidget>("bar-media-floppy");
        auto* picker = f.find<QComboBox>("media-picker-floppy");
        return disk && disk->isVisible() && picker && picker->isEnabled();
    }, 5000));
    CHECK(f.find<QWidget>("media-lamp-floppy") && f.find<QWidget>("media-side-floppy"));
    if (!disk) return;
    CHECK(f.waitFor([&] { return f.find<QWidget>("media-picker-cassette") != nullptr; }, 5000));
    f.run(100);
    auto* tape = f.find<QWidget>("media-picker-cassette");
    auto* bar = f.find<QWidget>(names::kControlBar);
    const int tapeX = tape ? tape->mapTo(bar, QPoint()).x() : -1;
    CHECK(tape && tapeX < disk->mapTo(bar, QPoint()).x());
    // The CE-150: its cassette where the CE-1600P's was, no disk controls.
    f.command("attach", Value::object({{"place", "printer"}, {"peripheral", "CE-150"}}));
    CHECK(f.waitFor([&] { return !f.find<QWidget>("bar-media-floppy"); }, 5000));
    f.run(100);
    tape = f.find<QWidget>("media-picker-cassette");
    CHECK(tape && tape->isVisible());
    CHECK_EQ(tape ? tape->mapTo(bar, QPoint()).x() : -2, tapeX);
}

// ── The settings ────────────────────────────────────────────────────────

// The Settings window, opened as a user does.
calcu::qt6::ShellSettingsWindow* openSettings(Fixture& f) {
    f.action("settings")->trigger();
    f.run(100);
    return f.w().shell().settingsWindow();
}

TEST(settings_pages_and_rows) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    auto* d = openSettings(f);
    CHECK(d && d->isVisible() && d->windowTitle() == "Settings" && !d->isModal());
    if (!d) return;
    std::vector<std::string> boxes;
    for (const auto& p : d->shown().pages) {
        for (const auto& g : p.groups) boxes.push_back(p.title + ": " + g.label);
        for (const auto& s : p.sections) {
            std::string line = p.title + "/" + s.title + ":";
            for (const auto& r : s.rows)
                if (r.row.widget != calcu::shell::DialogRow::Widget::Note && r.row.widget != calcu::shell::DialogRow::Widget::FolderList) line += " " + r.row.label + ",";
            boxes.push_back(line);
        }
    }
    std::vector<std::string> want{
        "General/Start: Startup model,",
        "General/Sound: Volume,",
        "Folders/Calc-U folder: Calc-U folder,",
        "Folders/Where file dialogs start: Presets, Programs,",
        "Folders/Host drive: PC-1600, PC-1500, PC-1403,",
#ifndef Q_OS_WIN
        "Developer/Serial ports: PC-1600 RS-232C, CE-158 port,",
#endif
        "Developer/Debug server for VS Code: Debug server, Port, Status,",
        "Developer/Logs: Largest trace file, App log keeps,"};
    std::vector<std::string> groups;
    for (const auto& group : cu1600::test::everyGroup()) groups.push_back("Models: " + calcu::settings::groupLabel(group));
    want.insert(want.begin() + 2, groups.begin(), groups.end());
    CHECK(checkList("boxes", boxes, want));
    // A first start: nothing is marked as changed (the fixture sets the startup model).
    for (const auto& p : d->shown().pages)
        for (const auto& s : p.sections)
            for (const auto& r : s.rows)
                if (r.resettable && r.row.key != "model") CHECK_EQ(r.row.section + "." + r.row.key, std::string());
    // The host's states.
    f.run(100);
    CHECK_EQ(d->findChild<QLabel*>("setting-debug-status")->text().toStdString(), std::string("Off"));
    CHECK(!d->findChild<QPushButton*>("setting-debug-status-action")->isEnabled());
#ifndef Q_OS_WIN
    CHECK_EQ(d->findChild<QLabel*>("setting-serial-ce158")->text().toStdString(), std::string("Closed: CE-158 not attached"));
    CHECK(!d->findChild<QPushButton*>("setting-serial-ce158-action")->isEnabled());
#endif
    d->close();
}

// The Calc-U folder: made with its folders, opened in the file manager; one
// that cannot be used says so where the line below the path is.
TEST(settings_calcu_folder) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    auto* d = openSettings(f);
    CHECK(d != nullptr);
    if (!d) return;
    d->showPage("folders");
    auto& file = AppPaths::folders().file();
    const std::string before = file.text("storage", "save-folder");
    auto send = [&](const std::string& folder) {
        f.window->shell().sendChecked(calcu::shell::commands::kSetSetting,
                                      Value::object({{"section", "storage"}, {"key", "save-folder"}, {"value", folder}}));
        f.run(100);
    };
    QTemporaryDir dir;
    const QString good = dir.filePath("Calc-U");
    send(good.toStdString());
    for (const char* name : {"Memory modules", "RAM cards", "Floppies", "Cassettes", "Screenshots", "Traces"})
        CHECK(QDir(good).exists(QString::fromLatin1(name)));
    auto* line = d->findChild<QLabel*>("setting-storage-save-folder-hint");
    auto* change = d->findChild<QPushButton*>("setting-storage-save-folder-change");
    CHECK(line && line->text().startsWith("Changing the folder does not move"));
    CHECK(d->findChild<QPushButton*>("setting-storage-save-folder-reset")->isVisible());
    CHECK(d->findChild<QPushButton*>("setting-storage-save-folder-open") != nullptr);
    shoot(d, "settings-folders");
    const int at = change->mapTo(d, QPoint()).y(), below = d->findChild<QWidget*>("setting-storage-folders")->mapTo(d, QPoint()).y();
    { QFile(dir.filePath("a-file")).open(QIODevice::WriteOnly); }
    send(dir.filePath("a-file/Calc-U").toStdString());
    CHECK_EQ(line->text().toStdString(), std::string(calcu::shell::kFolderNotUsable));
    CHECK(line->toolTip().contains("a-file"));
    CHECK(change->mapTo(d, QPoint()).y() == at && d->findChild<QWidget*>("setting-storage-folders")->mapTo(d, QPoint()).y() == below);
    shoot(d, "settings-folders-problem");
    // The folder is usable again when the window is opened the next time.
    d->close();
    QFile::remove(dir.filePath("a-file"));
    d->present();
    f.run(100);
    CHECK(line->text().startsWith("Changing the folder"));
    send(before);
    CHECK(line->text().startsWith("Changing the folder"));
    d->close();
}

// File ▸ Host Drive… starts in the folder of the running model's files, and a
// pick is remembered for those models only.
TEST(host_drive_folder_by_model) {
    SKIP_UNLESS_WINDOW();
    QTemporaryDir dir;
    for (const auto& [model, key] : {std::pair{"PC-1600", "host-drive-1600"}, std::pair{"PC-1500A", "host-drive-1500"},
                                     std::pair{"PC-1403H", "host-drive-1403"}}) {
        Fixture f(model);
        const QString folder = dir.filePath(QString::fromLatin1(key));
        QDir().mkpath(folder);
        QAction* mount = f.action(calcu::media::kItemHostDrive);
        CHECK(mount && mount->isEnabled());
        if (!mount) continue;
        f.folderAnswer = folder;
        mount->trigger();
        f.run(300);
        CHECK_EQ(AppPaths::folders().file().text("folders", key), folder.toStdString());
        f.folderAnswer.clear();
        mount = f.action(calcu::media::kItemHostDrive);   // mounting built the menu again
        CHECK(mount != nullptr);
        if (mount) mount->trigger();
        CHECK(f.folderStarts.size() == 2 && f.folderStarts.back() == folder);
    }
}

// The PC-1500's module chosen in the slot's picker gets the settings' folder
// unasked: one of the app's own when none was ever chosen, never the home
// folder; one that is not there is not mounted.
TEST(host_drive_folder_for_a_module) {
    SKIP_UNLESS_WINDOW();
    auto& file = AppPaths::folders().file();
    const std::string before = file.text("folders", "host-drive-1500");
    QTemporaryDir dir;
    const std::string gone = dir.filePath("gone").toStdString();
    const std::string own = cu1600::joinPath(AppPaths::paths().places().saveFolder(), "Host drive");
    for (const std::string& set : {std::string(), dir.path().toStdString(), gone}) {
        Fixture f("PC-1500A");
        file.set("folders", "host-drive-1500", set);
        f.command("attach", Value::object({{"place", "slot-1"}, {"peripheral", "Host drive"}}));
        f.run(300);
        const QAction* unmount = f.action(calcu::media::kItemUnmountHostDrive);
        CHECK(unmount != nullptr);
        if (!unmount) continue;
        CHECK_EQ(unmount->isEnabled(), set != gone);
        if (set != gone) {
            const QString name = QFileInfo(QString::fromStdString(set.empty() ? own : set)).fileName();
            CHECK(unmount->text().contains(name));
        }
        if (set.empty()) CHECK(QDir(QString::fromStdString(own)).exists());
    }
    file.set("folders", "host-drive-1500", before);
}

// The table of models: a row per group, its header above the rows, the
// columns in line; the ROM is the default model's.
TEST(settings_models_table) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    auto* d = openSettings(f);
    CHECK(d != nullptr);
    if (!d) return;
    d->showPage("models");
    f.run(50);
    auto picker = [&](const char* name) { return d->findChild<QComboBox*>(QString::fromLatin1(name)); };
    auto* byDefault = picker("setting-default-model-PC-1500");
    CHECK(byDefault && byDefault->isVisible() && byDefault->currentText() == "PC-1500A");
    CHECK(!picker("setting-default-model-PC-1600") && !picker("setting-rom-PC-1403H"));   // never a choice: text
    auto* off = picker("setting-rom-PC-1500A");
    CHECK(off && !off->isEnabled() && off->currentText() == "One ROM" && off->toolTip() == "The PC-1500A has one ROM");
    const int left = off ? off->mapTo(d, QPoint()).x() : 0;
    CHECK(picker("setting-rom-PC-1600") && picker("setting-rom-PC-1600")->mapTo(d, QPoint()).x() == left);

    byDefault->activated(byDefault->findText("PC-1500"));
    f.run(100);
    CHECK(AppPaths::folders().file().text("default-model", "PC-1500") == "PC-1500");
    CHECK(!picker("setting-rom-PC-1500A"));
    auto* rom = picker("setting-rom-PC-1500");
    CHECK(rom && rom->isEnabled() && rom->currentText() == "A04" && rom->mapTo(d, QPoint()).x() == left);
    rom->activated(rom->findText("A01"));
    f.run(100);
    CHECK(AppPaths::folders().file().text("rom", "PC-1500") == "A01");
    CHECK_EQ(picker("setting-rom-PC-1500")->accessibleName().toStdString(), std::string("ROM of PC-1500"));
    auto* reset = d->findChild<QPushButton*>("setting-rom-PC-1500-reset");
    CHECK(reset && reset->isVisible() && reset->toolTip() == "Reset to A04");
    reset->click();
    f.run(100);
    CHECK(AppPaths::folders().file().text("rom", "PC-1500").empty() && picker("setting-rom-PC-1500")->currentText() == "A04");

    // A preset whose file is gone, on every page.
    AppPaths::folders().file().set("preset", "PC-1600", "/no/such/lab.yaml");
    f.run(100);
    CHECK_EQ(picker("setting-preset-PC-1600")->currentText().toStdString(), std::string("Missing: lab.yaml"));
    CHECK(picker("setting-preset-PC-1600")->toolTip() == "/no/such/lab.yaml");
    CHECK_EQ(d->findChild<QLabel*>("settings-message")->text().toStdString(),
             std::string("PC-1600: preset lab.yaml not found. It starts without a preset."));
    shoot(d, "settings-missing");
    // In the smallest window only the rows scroll; every row can be reached.
    d->resize(d->minimumSize());
    f.run(50);
    shoot(d, "settings-smallest");
    CHECK(d->findChild<QWidget*>("settings-models")->isVisible());
    d->close();
    AppPaths::folders().file().set("preset", "PC-1600", "");
    AppPaths::folders().file().set("default-model", "PC-1500", "");
}

// A change is written at once and marked; the reset takes it back, its
// place stays and the control has the focus.
TEST(settings_change_and_reset) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    auto* d = openSettings(f);
    CHECK(d != nullptr);
    if (!d) return;
    auto* volume = d->findChild<QSlider*>("setting-sound-volume");
    auto* reset = d->findChild<QPushButton*>("setting-sound-volume-reset");
    CHECK(volume && volume->value() == 50 && reset && !reset->isVisible());
    const int left = volume->mapTo(d, QPoint()).x();
    volume->setValue(30);
    f.run(100);
    CHECK(d->findChild<QLabel*>("setting-sound-volume-shown")->text() == QStringLiteral("30"));
    CHECK(reset->isVisible() && reset->toolTip() == QStringLiteral("Reset to 50"));
    CHECK_EQ(volume->mapTo(d, QPoint()).x(), left);
    reset->click();
    f.run(100);
    CHECK_EQ(volume->value(), 50);
    CHECK(!reset->isVisible());
    CHECK(d->focusWidget() == volume);
    auto* model = d->findChild<QComboBox*>("setting-startup-model");
    CHECK(model && model->findData(QStringLiteral("PC-1500")) >= 0 && model->findText(QStringLiteral("PC-1500 / 1500A / 1500D / 1501")) >= 0);
    model->activated(model->findData(QStringLiteral("PC-1600")));
    f.run(50);
    CHECK(AppSettings::startupModelPreference() == QStringLiteral("PC-1600"));
    CHECK(d->findChild<QLabel*>("setting-startup-model-hint")->text() == QStringLiteral("Starts the PC-1600."));
    // A number typed waits for Enter or the field left, whatever comes meanwhile.
    d->showPage("developer");
    auto* size = d->findChild<QSpinBox*>("setting-trace-max-file-size-mb");
    size->setFocus();
    size->selectAll();
    QTest::keyClicks(size, "70");
    f.run(100);
    CHECK_EQ(size->text().toStdString(), std::string("70"));
    CHECK_EQ(AppSettings::settings().file().integer("trace", "max-file-size-mb"), 50L);
    QTest::keyClick(size, Qt::Key_Return);
    f.run(50);
    CHECK_EQ(AppSettings::settings().file().integer("trace", "max-file-size-mb"), 70L);
    CHECK(d->isVisible());   // Enter is the field's
    d->close();
}

// The list of pages by the keyboard; the page is there again at the next open.
TEST(settings_page_remembered) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    auto* d = openSettings(f);
    CHECK(d != nullptr);
    if (!d) return;
    CHECK_EQ(d->page(), std::string("general"));
    auto* list = d->findChild<QListWidget*>("settings-pages");
    CHECK(d->focusWidget() == list);
    QTest::keyClick(list, Qt::Key_Down);
    QTest::keyClick(list, Qt::Key_Down);
    f.run(50);
    CHECK_EQ(d->page(), std::string("folders"));
    CHECK_EQ(AppSettings::settings().file().text("window", "settings-section"), std::string("folders"));
    QTest::keyClick(d, Qt::Key_Escape);
    f.run(50);
    CHECK(!d->isVisible());
    openSettings(f);
    CHECK(d->isVisible());
    CHECK_EQ(d->page(), std::string("folders"));
    // It goes with the main window.
    f.w().close();
    f.run(50);
    CHECK(!d->isVisible());
}

// ── "Loading…" and notices ──────────────────────────────────────────────

TEST(loading_after_500_ms_blocks_nothing) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1600");
    // A preset that runs at full speed for long (DiskWorks boots its disk).
    f.w().host().send(calcu::sessions::CommandName{"load-preset"},
                      Value::object({{"ref", "examples:pc1600/plotter/lissajou-1600.pc1600"}}));
    f.run(300);
    const bool busyAt300 = f.busy();
    CHECK(busyAt300 && !f.w().shell().loadingShown());
    if (!busyAt300) return;
    f.waitFor([&] { return f.w().shell().loadingShown() || !f.busy(); }, 1500);
    CHECK(f.w().shell().loadingShown());
    // Nothing blocked: the model picker, Reset and Cold boot can be used.
    CHECK(f.find<QComboBox>(names::kBarModel)->isEnabled());
    CHECK(f.action("reset")->isEnabled() && f.action("cold-boot")->isEnabled());
    // The peripherals' and the variants' choices are not.
    CHECK(!f.action("variant-model-Old")->isEnabled());
    f.action("reset")->trigger();   // ends the operation
    CHECK(f.waitFor([&] { return !f.busy(); }, 10000));
    f.run(50);
    CHECK(!f.w().shell().loadingShown());
}

TEST(qt_controls_disabled_while_loading) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1600");
    f.command("attach", Value::object({{"place", "printer"}, {"peripheral", "CE-1600P"}}));
    f.w().host().send(calcu::sessions::CommandName{"load-preset"},
                      Value::object({{"ref", "examples:pc1600/plotter/lissajou-1600.pc1600"}}));
    CHECK(f.waitFor([&] { return f.busy(); }, 2000));
    f.run(100);
    CHECK(f.busy());
    CHECK(!f.find<QToolButton>(names::barPlace("interface"))->isEnabled());
    auto* printer = f.find<QComboBox>(names::barPlace("printer"));
    CHECK(printer && printer->isEnabled());   // the place as a whole; its choices are disabled
    CHECK(!f.action("peripheral-interface-CE-158")->isEnabled());
    CHECK(f.find<QComboBox>(names::kBarModel)->isEnabled());
    f.action("cold-boot")->trigger();
    CHECK(f.waitFor([&] { return !f.busy(); }, 10000));
}

TEST(notice_without_title) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    f.w().shell().sendChecked(calcu::sessions::CommandName{"load-preset"}, Value::object({{"ref", "/no/such/preset.pc1500"}}));
    CHECK(f.waitFor([&] { return f.find<QMessageBox>(names::kNotice) != nullptr; }, 5000));
    auto* box = f.find<QMessageBox>(names::kNotice);
    if (!box) return;
    CHECK(box->windowTitle().isEmpty() && !box->text().isEmpty());
    if (auto* ok = box->findChild<QAbstractButton*>(names::kNoticeOk)) ok->click();
    f.run(50);
}

// ── Help and About ──────────────────────────────────────────────────────

TEST(help_opens_calc_u_org_1600) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    f.action("help")->trigger();
    CHECK(f.opened.size() == 1 && f.opened[0] == QUrl(QStringLiteral("https://calc-u.org/1600/")));
}

TEST(about_shows_name_version_summary_and_links) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    f.action("about")->trigger();
    f.run(50);
    auto* d = f.find<QDialog>(names::kAboutDialog);
    CHECK(d && d->isVisible());
    if (!d) return;
    CHECK(d->findChild<QLabel*>("about-name")->text().contains(QStringLiteral("Calc-U-1600")));
    CHECK(d->findChild<QLabel*>("about-version")->text().startsWith(QStringLiteral("Version ")));
    QStringList texts;
    for (QLabel* l : d->findChildren<QLabel*>()) texts << l->text();
    const QString all = texts.join(QLatin1Char('\n'));
    CHECK(all.contains(QStringLiteral("pocket computers")));
    CHECK(all.contains(QStringLiteral("https://github.com/tinue/Calc-U\"")));
    CHECK(all.contains(QStringLiteral("https://github.com/tinue/Calc-U/issues")));
    CHECK(all.contains(QStringLiteral("Package: ")));   // self-built here, the package jobs set theirs
    CHECK(all.contains(QStringLiteral("Built: 20")));    // generated/BuildTime.cpp
    d->close();
}

// ── The layout ──────────────────────────────────────────────────────────

TEST(layout_faceplate_bar_panel_row) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    QWidget* face = f.w().faceplate();
    QWidget* bar = f.find<QWidget>(names::kControlBar);
    calcu::qt6::PanelArea* panels = f.w().shell().panelArea();
    CHECK(face->geometry().bottom() < bar->geometry().top() && bar->geometry().bottom() < panels->geometry().top());
    QWidget* inspector = f.w().inspector();
    QWidget* paper = panels->panel("paper");
    CHECK(inspector && inspector->isVisible() && paper && paper->isVisible());
    if (inspector && paper) CHECK(inspector->x() < paper->x());
    auto* ce158 = f.find<QWidget>("ce158printer");
    CHECK(ce158 && !ce158->isVisible());
    f.command("attach", Value::object({{"place", "interface"}, {"peripheral", "CE-158"}}));
    CHECK(f.waitFor([&] { return ce158->isVisible(); }, 3000));
    if (paper) CHECK(paper->x() < ce158->x());
}

#ifndef _WIN32   // no pseudo-terminals there
// The CE-158 panel's line names the serial port file: the panel shows before
// the file is made, so the line must follow it.
TEST(ce158_panel_names_its_serial_port_file) {
    SKIP_UNLESS_WINDOW();
    const Value ce158 = Value::object({{"place", "interface"}, {"peripheral", "CE-158"}});
    for (const char* model : {"PC-1500", "PC-1500A", "PC-1600"}) {
        Fixture f(model);
        auto* panel = f.find<QWidget>("ce158printer");
        CHECK(panel != nullptr);
        if (!panel) return;
        auto named = [&] {
            for (QLabel* l : panel->findChildren<QLabel*>())
                if (l->text().contains(QLatin1String(cu1600::kCe158LinkFile))) return true;
            return false;
        };
        f.command("attach", ce158);
        CHECK(f.waitFor([&] { return panel->isVisible() && named(); }, 3000));
        // Unplugged and plugged in again: a new file, named again.
        f.command("detach", Value::object({{"place", "interface"}}));
        CHECK(f.waitFor([&] { return !panel->isVisible(); }, 3000));
        f.command("attach", ce158);
        CHECK(f.waitFor([&] { return panel->isVisible() && named(); }, 3000));
    }
}
#endif

// The view rule: a window whose room below the faceplate is too small for
// the panels' row shows the calculator alone, the bar right below the
// faceplate; a taller one has the panels again.
TEST(short_window_calculator_alone) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    QWidget* face = f.w().faceplate();
    QWidget* bar = f.find<QWidget>(names::kControlBar);
    CHECK(f.w().panelsShown());
    f.w().resize(1430, 600);
    f.run(50);
    CHECK(!f.w().panelsShown());
    CHECK(bar && bar->geometry().top() - face->geometry().bottom() <= 8);
    f.w().resize(1430, 1000);
    f.run(50);
    CHECK(f.w().panelsShown());
}

// The view rule's debugger (SharpChrome's debuggerMinWidth): a window
// narrower than it has the INSPECTOR or the paper, the paper only while a
// plotter is plugged in; a wide one both, the INSPECTOR first.
TEST(narrow_window_inspector_or_paper) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    QWidget* inspector = f.w().inspector();
    QWidget* paper = f.w().shell().panelArea()->panel("paper");
    f.w().resize(640, 1000);
    f.run(50);
    CHECK(f.w().panelsShown());
    CHECK(inspector->isVisible() && paper && !paper->isVisible());
    f.command("attach", Value::object({{"place", "printer"}, {"peripheral", "CE-150"}}));
    CHECK(f.waitFor([&] { return paper->isVisible() && !inspector->isVisible(); }, 3000));
    f.w().resize(1430, 1000);
    f.run(50);
    CHECK(inspector->isVisible() && paper->isVisible() && inspector->x() < paper->x());
}

// The paper in its own window is never in the row: the INSPECTOR alone,
// in a wide window too; back, both again.
TEST(paper_own_window_inspector_alone_in_the_row) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    calcu::qt6::PanelArea* area = f.w().shell().panelArea();
    QWidget* inspector = f.w().inspector();
    QWidget* paper = area->panel("paper");
    f.w().resize(1430, 1000);
    f.run(50);
    auto* button = paper->findChild<QToolButton*>(QStringLiteral("paper-window"));
    CHECK(button && button->isVisible());
    if (!button) return;
    button->click();
    f.run(50);
    CHECK(area->paperOwnWindow() && paper->window() != &f.w() && paper->isVisible());
    CHECK(f.w().panelsShown() && inspector->isVisible());
    button->click();
    f.run(50);
    CHECK(!area->paperOwnWindow() && paper->window() == &f.w());
    CHECK(inspector->isVisible() && paper->isVisible() && inspector->x() < paper->x());
}

// The bar below the faceplate by the library's rule (shell::barFit): as
// wide as the faceplate's art, centred under it; its labels ("Cassette:",
// "More") only where the whole bar fits the art with them.
TEST(bar_fitted_below_the_faceplate) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    f.command("attach", Value::object({{"place", "printer"}, {"peripheral", "CE-150"}}));
    auto* bar = f.find<QWidget>(names::kControlBar);
    auto* more = f.find<QToolButton>(names::kBarMore);
    CHECK(f.waitFor([&] { return f.find<QWidget>("media-picker-cassette") != nullptr; }, 15000));
    if (!f.find<QWidget>("media-picker-cassette")) return;
    f.w().resize(1430, 1000);
    f.run(50);
    const double art = f.w().faceplate()->artWidth();
    CHECK(std::abs(bar->width() - art) <= 2);
    const int centre = f.w().faceplate()->mapTo(&f.w(), QPoint(f.w().faceplate()->width() / 2, 0)).x();
    CHECK(std::abs(bar->mapTo(&f.w(), QPoint(bar->width() / 2, 0)).x() - centre) <= 2);
    QWidget* cassette = f.find<QWidget>("media-picker-cassette")->parentWidget();
    auto cassetteLabel = [&] {
        for (QLabel* l : cassette->findChildren<QLabel*>())
            if (l->text() == QStringLiteral("Cassette:")) return l;
        return static_cast<QLabel*>(nullptr);
    };
    CHECK(cassetteLabel() && cassetteLabel()->isVisible() && more->text().contains(QStringLiteral("More")));
    // Narrow: the labels go, the bar is as wide as its controls need.
    f.w().resize(520, 1000);
    f.run(100);
    CHECK(cassetteLabel() && !cassetteLabel()->isVisible() && !more->text().contains(QStringLiteral("More")));
    CHECK(bar->width() >= f.w().faceplate()->artWidth() - 2);
}

// A window too narrow for the whole bar: the CE-158, then the printer, then
// the model leave it (the menus have them), so that the window and its
// faceplate shrink further; the slots stay where they were.
TEST(bar_drops_controls_in_a_narrow_window) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    auto* bar = f.find<QWidget>(names::kControlBar);
    auto* model = f.find<QWidget>(names::kBarModel);
    auto* printer = f.find<QWidget>(names::barPlace("printer"));
    auto* interface = f.find<QWidget>(names::barPlace("interface"));
    auto* slot = f.find<QWidget>(names::barSlot("slot-1"));
    CHECK(bar && model && printer && interface && slot);
    if (!bar || !model || !printer || !interface || !slot) return;
    f.w().resize(1430, 1000);
    f.run(100);
    CHECK(model->isVisible() && printer->isVisible() && interface->isVisible());
    const int slotX = slot->mapTo(bar, QPoint(0, 0)).x();
    const double wide = f.w().faceplate()->artWidth();
    // As narrow as it goes, short enough for the calculator alone (the
    // panels have their own least width). Twice: the window's least width
    // follows the bar's once the bar is fitted in its room.
    for (int i = 0; i < 2; ++i) {
        f.w().resize(100, 260);
        f.run(200);
    }
    CHECK(!interface->isVisible() && !printer->isVisible() && !model->isVisible());
    CHECK(slot->isVisible());
    CHECK(f.w().faceplate()->artWidth() < wide);
    CHECK(bar->width() <= f.w().centralWidget()->width());
    f.w().resize(1430, 1000);
    f.run(200);
    CHECK(model->isVisible() && printer->isVisible() && interface->isVisible());
    CHECK_EQ(slot->mapTo(bar, QPoint(0, 0)).x(), slotX);
}

// ── Copy Screen ─────────────────────────────────────────────────────────

TEST(copy_screen_picture_and_text) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1600");
    f.command("type", Value::object({{"text", "PRINT 815"}}));
    f.waitFor([&] {
        LcdText t;
        return f.w().controller()->lcdText(&t) && t.text().find("815") != std::string::npos;
    }, 3000);
    f.action("copy-screen")->trigger();
    CHECK(!f.clipboardImage.isNull() && f.clipboardImage.dotsPerMeterX() > 0);
    CHECK(f.clipboardText.contains(QStringLiteral("815")));
}

// ── The faceplate's input ───────────────────────────────────────────────

namespace {
std::vector<std::string> held(Fixture& f) {
    std::vector<std::string> out;
    const Value v = f.w().host().value(calcu::typing::kHeldKeysTopic);
    for (const auto& k : calcu::shell::read::elements(v, "live"))
        if (k.string()) out.push_back(*k.string());
    return out;
}
} // namespace

TEST(key_under_pointer_pc1500_pc1600) {
    SKIP_UNLESS_WINDOW();
    for (const char* model : {"PC-1500A", "PC-1600"}) {
        Fixture f(model);
        calcu::qt6::FaceplateView* face = f.w().faceplate();
        // A key's centre: that key, held while the pointer is down.
        const QPoint e = face->keyCentre(QStringLiteral("enter"));
        CHECK(e.x() > 0);
        click(face, e, true);
        CHECK(f.waitFor([&] { return held(f) == std::vector<std::string>{"enter"}; }, 1000));
        click(face, e, false);
        CHECK(f.waitFor([&] { return held(f).empty(); }, 1000));
        // A point in the gap below a key, within the distance (24 pixels):
        // that key, as a touch on the Web.
        const calcu::shell::HitMap map = cu1600::faceplateHitMap(calcu::machine::ModelId{model});
        const double s = face->scale();
        for (const auto& [id, r] : map.keys) {
            if (id.value != "enter") continue;
            const QPoint gap(static_cast<int>((r.x + r.w / 2) * s), static_cast<int>((r.y + r.h) * s) + 6);
            CHECK(calcu::shell::keyAt(map, s, gap.x(), gap.y()) == calcu::machine::KeyId{"enter"});
        }
    }
}

// The art letterboxed in a faceplate wider than it: a click on a key still
// holds that key (the hit map starts at the art's corner, not the widget's;
// a click on SML held SPACE before).
TEST(key_under_pointer_art_letterboxed) {
    SKIP_UNLESS_WINDOW();
    for (const char* model : {"PC-1500A", "PC-1600"}) {
        Fixture f(model);
        calcu::qt6::FaceplateView* face = f.w().faceplate();
        face->resize(face->width() * 2, face->height());
        CHECK(face->origin().x() > 0);
        for (const char* key : {"sml", "q", "right"}) {
            const QPoint c = face->keyCentre(QString::fromLatin1(key));
            click(face, c, true);
            CHECK(f.waitFor([&] { return held(f) == std::vector<std::string>{key}; }, 1000));
            click(face, c, false);
            CHECK(f.waitFor([&] { return held(f).empty(); }, 1000));
        }
    }
}

// A tap of the host's SHIFT is down and up at once, too short
// for the held keys: the faceplate flashes the SHIFT key instead.
TEST(shift_tap_flashes_the_key) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1600");
    calcu::qt6::FaceplateView* face = f.w().faceplate();
    const auto shows = [face] {
        const auto k = face->shownKeys();
        return std::find(k.begin(), k.end(), std::string("shift")) != k.end();
    };
    CHECK(!shows());
    QKeyEvent down(QEvent::KeyPress, Qt::Key_Shift, Qt::ShiftModifier);
    QKeyEvent up(QEvent::KeyRelease, Qt::Key_Shift, Qt::NoModifier);
    QCoreApplication::sendEvent(&f.w(), &down);
    QCoreApplication::sendEvent(&f.w(), &up);
    CHECK(shows());
    CHECK(f.waitFor([&] { return !shows(); }, 1000));
}

TEST(display_hold_full_speed) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    calcu::qt6::FaceplateView* face = f.w().faceplate();
    const QPoint lcd = face->lcd()->geometry().center();
    click(face, lcd, true);
    CHECK(f.waitFor([&] { return calcu::shell::read::text(f.w().host().value(calcu::sessions::kBusyTopic), "speed") == "full"; }, 1000));
    click(face, lcd, false);
    CHECK(f.waitFor([&] { return calcu::shell::read::text(f.w().host().value(calcu::sessions::kBusyTopic), "speed") == "regular"; }, 1000));
}

// ── The shot runner on attach ───────────────────────────────────────────

#ifdef CALCU_ATTACH
TEST(shot_scenario_through_attach) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1600");
    auto product = cu1600::makeHarnessProduct();
    CHECK(f.w().host().openAttach(*product, 0,
                                  f.w().controller()->app().libraryParts())
              .empty());
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("t.shots.yaml"));
    {
        std::ofstream out(path.toStdString());
        out << "out: shots\n"
               "shots:\n"
               "  - name: one\n"
               "    preset: examples:pc1600/startup/default-pc1600.pc1600\n"
               "    steps:\n"
               "      - key: cl\n"
               "      - type: PRINT 4711\n"
               "      - wait-idle\n"
               "      - expect-lcd: \"4711\"\n"
               "    capture: { target: lcd, file: one.png }\n"
               "  - name: two\n"
               "    steps:\n"
               "      - cold-boot\n"
               "      - wait-idle\n"
               "      - expect-no-lcd: \"4711\"\n"
               "    capture: { target: control-bar, file: two.png }\n";
    }
    ShotScenario scenario;
    QString error;
    CHECK(parseShotScenario(path, &scenario, &error));
    if (!error.isEmpty()) std::fprintf(stderr, "  %s\n", qPrintable(error));
    int exit = -1;
    ShotRunner runner(&f.w(), scenario, ShotRunner::Options{}, f.w().host().attachPort());
    QObject::connect(&runner, &ShotRunner::finished, [&exit](int code) { exit = code; });
    runner.start();
    CHECK(f.waitFor([&] { return exit >= 0; }, 60000));
    CHECK_EQ(exit, 0);
    CHECK(QFileInfo::exists(dir.filePath(QStringLiteral("shots/one.png"))) && QFileInfo::exists(dir.filePath(QStringLiteral("shots/two.png"))));
}
#endif

// ── ROMs missing ────────────────────────────────────────────────────────

TEST(roms_missing_in_window) {
    SKIP_UNLESS(romsPresent(), "no ROMs in roms/");
    SKIP_UNLESS(romsMissingRun(), "run by CalcU1600QtTests.romsMissing");
    Fixture f("PC-1600", /*started=*/false);
    f.run(500);
    QWidget* missing = f.w().shell().romsMissingView();
    CHECK(missing && missing->isVisible());
    CHECK(!f.w().faceplate()->isVisible());
    CHECK(!f.find<QWidget>(names::kControlBar)->isVisible());
    CHECK(checkList("menus", menuTitles(f.w().menuBar()), {"File", "Help"}));
    auto* label = qobject_cast<QLabel*>(missing);
    CHECK(label && label->text().contains(QStringLiteral("PC1600-P2-B6-new.bin")));
    CHECK(label && label->text().startsWith(QStringLiteral("Calc-U-1600 cannot start: no model has all its ROM files.\n")));
    CHECK(label && (label->alignment() & Qt::AlignLeft));
    // CALCU1600_QT_SHOTS: a folder for the picture of the view.
    if (const char* dir = std::getenv("CALCU1600_QT_SHOTS"))
        CHECK(f.w().grab().save(QDir(QString::fromLocal8Bit(dir)).filePath(QStringLiteral("roms-missing.png"))));
    f.action("about")->trigger();
    f.run(50);
    CHECK(f.find<QDialog>(names::kAboutDialog) && f.find<QDialog>(names::kAboutDialog)->isVisible());
    f.action("help")->trigger();
    CHECK(f.opened.size() == 1);
    CHECK(f.w().isVisible());   // the app runs on, the text in place of the calculator
}

// ── Load Program… ───────────────────────────────────────────────────────

TEST(file_items_and_filters) {
    SKIP_UNLESS_WINDOW();
    Fixture f;
    f.action(calcu::shell::actions::kLoadProgram)->trigger();
    CHECK(f.fileAsks.size() == 1);
    if (f.fileAsks.size() != 1) return;
    CHECK(f.fileAsks[0] == "Load Program" &&
          f.fileFilters[0].startsWith(QStringLiteral("Programs (*.bas *.bbin *.tap *.img *.wav *.bin *.asm)")));
    // The start folder of [folders] programs: the one it last used.
    f.fileAnswer = QString::fromStdString(std::string(CALCU1600_DIR) + "/examples/pc1600/basic/hanoi.bas");
    answerNextModal();
    f.action(calcu::shell::actions::kLoadProgram)->trigger();
    f.run(300);
    f.fileAnswer.clear();
    f.action(calcu::shell::actions::kLoadProgram)->trigger();
    CHECK(f.fileStarts.back().endsWith(QStringLiteral("examples/pc1600/basic")));
    // A preset chosen there is refused, as a notice.
    f.fileAnswer = QString::fromStdString(std::string(CALCU1600_DIR) + "/examples/pc1600/basic/hanoi.pc1600");
    f.action(calcu::shell::actions::kLoadProgram)->trigger();
    CHECK(f.waitFor([&] { return f.find<QMessageBox>(names::kNotice) != nullptr; }, 5000));
    auto* box = f.find<QMessageBox>(names::kNotice);
    if (!box) return;
    CHECK(box->text().contains(QStringLiteral("hanoi.pc1600 is a preset; use Load Preset… to load it.")));
    if (auto* ok = box->findChild<QAbstractButton*>(names::kNoticeOk)) ok->click();
    f.run(50);
}

// ── Opening files: drop, Open With, the Dock, a file name at the start ──

namespace {
const QString kExample = QString::fromStdString(std::string(CALCU1600_DIR) + "/tests/fixtures/presets/hanoi.pc1600");   // with `model:`
} // namespace

TEST(drop_onto_window_opens_preset) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1500A");
    CHECK(dropFile(f.w(), kExample));
    CHECK(f.waitFor([&] { return f.model() == "PC-1600"; }, 10000));
    f.waitIdle();
}

TEST(open_with_and_dock_drop_open_preset) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1500A");
    // The Dock icon and Finder's Open With reach the app as QFileOpenEvent.
    calcu::qt6::FileOpenFilter filter;
    filter.setHandler([&f](const QString& p) { f.w().openFile(p, calcu::opening::Way::OpenWith); });
    qApp->installEventFilter(&filter);
    QFileOpenEvent e(kExample);
    QCoreApplication::sendEvent(qApp, &e);
    qApp->removeEventFilter(&filter);
    CHECK(f.waitFor([&] { return f.model() == "PC-1600"; }, 10000));
    f.waitIdle();
}

TEST(open_with_bin_runs_the_machine_code_flow) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1600");
    const std::string bin = std::string(CALCU1600_DIR) + "/examples/pc1600/machine-code/CALCULAT.BIN";
    SKIP_UNLESS(std::filesystem::exists(bin), "no machine-code fixture");
    // It has a header: no dialog; what was loaded and how to start it in the INSPECTOR.
    f.w().openFile(QString::fromStdString(bin), calcu::opening::Way::OpenWith);
    f.run(1500);
    CHECK(QApplication::activeModalWidget() == nullptr);
    auto* out = f.w().inspector()->findChild<QPlainTextEdit*>("debugpanel-output");
    CHECK(out && out->toPlainText().contains(QStringLiteral("CALCULAT.BIN: Loaded")) &&
          out->toPlainText().contains(QStringLiteral("Start it:")));
}

TEST(start_with_a_file_name) {
    SKIP_UNLESS_WINDOW();
    // main.cpp: the last argument that names a file, opened as the start's.
    const std::vector<std::string> args{"Calc-U-1600", "-NSDocumentRevisionsDebugMode", "YES", kExample.toStdString()};
    const auto start = calcu::opening::startFile(args, [](const std::string& p) { return std::filesystem::exists(p); });
    CHECK(start && *start == kExample.toStdString());
    Fixture f("PC-1500A", /*started=*/false);
    f.w().openFile(QString::fromStdString(*start), calcu::opening::Way::Start);
    CHECK(f.waitFor([&] { return f.model() == "PC-1600"; }, 15000));
    f.waitIdle();
}

// ── The loaders' questions: which program, which address ────────────────

namespace {

// Inspects the next modal dialog once it shows, then rejects it; `shot`:
// its picture's name.
void inspectNextModal(std::function<void(QWidget*)> inspect, const char* shot = "") {
    onNextModal([inspect = std::move(inspect), shot](QWidget* m) {
        shoot(m, shot);
        inspect(m);
        if (auto* d = qobject_cast<QDialog*>(m)) d->reject();
    });
}

std::vector<char> readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<char>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// The tape's data chunk twice: a WAV with two files (as loader_part_tests).
std::vector<char> doubledTape(const std::vector<char>& wav) {
    auto u8 = [&](std::size_t i) { return static_cast<std::uint32_t>(static_cast<unsigned char>(wav[i])); };
    for (std::size_t i = 12; i + 8 <= wav.size();) {
        const std::uint32_t size = u8(i + 4) | u8(i + 5) << 8 | u8(i + 6) << 16 | u8(i + 7) << 24;
        if (std::equal(wav.begin() + static_cast<long>(i), wav.begin() + static_cast<long>(i) + 4, "data")) {
            std::vector<char> out(wav.begin(), wav.begin() + static_cast<long>(i + 8 + size));
            out.insert(out.end(), wav.begin() + static_cast<long>(i + 8), wav.begin() + static_cast<long>(i + 8 + size));
            const std::uint32_t doubled = size * 2, riff = static_cast<std::uint32_t>(out.size() - 8);
            for (int b = 0; b < 4; ++b) {
                out[i + 4 + static_cast<std::size_t>(b)] = static_cast<char>(doubled >> (8 * b));
                out[4 + static_cast<std::size_t>(b)] = static_cast<char>(riff >> (8 * b));
            }
            return out;
        }
        i += 8 + size + (size & 1);
    }
    return {};
}

} // namespace

TEST(qt_wav_with_several_programs_asks_which_one) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1500A");
    QTemporaryDir dir;
    const QString wav = dir.filePath(QStringLiteral("two.wav"));
    {
        const std::vector<char> two = doubledTape(readFile(std::string(CALCU1600_DIR) + "/tests/fixtures/tape/pc1500_tape.wav"));
        std::ofstream(wav.toStdString(), std::ios::binary).write(two.data(), static_cast<std::streamsize>(two.size()));
    }
    f.fileAnswer = wav;
    int items = -1;
    inspectNextModal([&items](QWidget* m) {
        if (auto* box = m ? m->findChild<QComboBox*>() : nullptr) items = box->count();
        else if (auto* list = m ? m->findChild<QAbstractItemView*>() : nullptr) items = list->model()->rowCount();
    }, "load-choice");
    f.action(calcu::shell::actions::kLoadProgram)->trigger();
    f.run(100);
    CHECK_EQ(items, 2);
}

TEST(qt_headerless_code_asks_the_address) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1500A");
    QTemporaryDir dir;
    const QString bin = dir.filePath(QStringLiteral("rtn.bin"));
    {
        const char code[] = {static_cast<char>(0xFD), static_cast<char>(0x88), static_cast<char>(0x9A), static_cast<char>(0x9A)};
        std::ofstream(bin.toStdString(), std::ios::binary).write(code, sizeof code);
    }
    f.fileAnswer = bin;
    QString title;
    bool addressField = false;
    inspectNextModal([&](QWidget* m) {
        if (!m) return;
        title = m->windowTitle();
        addressField = m->findChild<QLineEdit*>() != nullptr;
    }, "load-address");
    f.action(calcu::shell::actions::kLoadProgram)->trigger();
    f.run(100);
    CHECK(addressField);
    if (!addressField) std::fprintf(stderr, "  dialog: %s\n", qPrintable(title));
}

TEST(drop_disk_file_used_where_it_lies) {
    SKIP_UNLESS_WINDOW();
    Fixture f("PC-1600");
    f.command("attach", Value::object({{"place", "printer"}, {"peripheral", "CE-1600P"}}));
    const QString disk = QString::fromStdString(std::string(CALCU1600_DIR) + "/examples/pc1600/dwx/Progs.floppy.yaml");
    CHECK(dropFile(f.w(), disk));
    // The disk in the CE-1600F, by the name of the file it lies in.
    CHECK(f.waitFor([&] {
        auto* picker = f.find<QComboBox>("media-picker-floppy");
        return picker && picker->currentText().contains(QStringLiteral("Progs"));
    }, 10000));
}
