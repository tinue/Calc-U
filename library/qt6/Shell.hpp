#pragma once
#include "qt6/SessionHost.hpp"
#include "settings/SettingsFile.hpp"
#include "shell/BarModel.hpp"
#include "shell/Chrome.hpp"
#include "shell/HitMap.hpp"
#include "shell/Inputs.hpp"
#include "shell/Loading.hpp"
#include "shell/MenuModel.hpp"
#include "shell/Notices.hpp"
#include "shell/SettingsModel.hpp"
#include "shell/ShellProduct.hpp"
#include <QObject>
#include <QPointF>
#include <QString>
#include <QUrl>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <vector>

class QHBoxLayout;
class QMainWindow;
class QTimer;
class QWidget;

// The shell of the Qt6 component set: puts the menu bar, the control bar,
// the settings and About dialogs, the notices, "Loading…", the area for
// panels and the pointer on the faceplate on a product's QMainWindow, drawn
// from the session's topics through a SessionHost, and carries out the
// program flows of a product with a program loader (ProgramLoading). It
// names no model and no product: all of that is in the ShellProduct. The
// product places controlBar(),
// panelArea() and romsMissingView() in its own layout.

namespace calcu::qt6 {

class FaceplateInput;
class PanelArea;
class ProgramLoading;
class ShellAbout;
class ShellControlBar;
class ShellLoading;
class ShellMenus;
class ShellNotices;
class ShellSettingsDialog;
class ShellSettingsWindow;

struct ShellOptions {
    shell::Traits traits{true, true, false};
    shell::InputNames names{};
    std::function<void()> copyScreen;   // Edit ▸ Copy Screen, where the product has it
    // The product's settings file, for the paper's own window on a desktop
    // window: [window] paper-own-window and the window's place. None: the
    // paper stays in the main window (no button).
    settings::SettingsFile* windowSettings = nullptr;
};

// The file and folder dialogs and the browser (the tests replace them).
struct ShellChoosers {
    // A file to open (Load Preset…, "Choose…"): empty when cancelled.
    std::function<QString(QWidget* parent, const QString& title, const QString& start, const QString& filter)> file;
    std::function<QString(QWidget* parent, const QString& title, const QString& start)> folder;   // "Change…"
    std::function<bool(const QUrl&)> openUrl;   // Help; its result is ignored
    std::function<QString()> clipboardText;     // Paste Text
    std::function<void(const QString&)> copyText;   // Settings' "Copy path"
};

class Shell : public QObject {
    Q_OBJECT
public:
    Shell(QMainWindow&, SessionHost&, shell::ShellProduct, shell::DialogSpec, ShellOptions = {});
    ~Shell() override;

    QWidget* controlBar();            // the product places it below its faceplate
    // A row of the product's layout that holds the bar centred under the
    // faceplate, as wide as fitBar() lets it be.
    QHBoxLayout* centredBarRow();
    // The bar below a faceplate this wide, in a room this wide: its labels
    // and width by the library's rule (shell::barFit); the product calls it
    // whenever its faceplate's size changes, the bar refits itself when its
    // controls change.
    void fitBar(double faceplate, double room = std::numeric_limits<double>::infinity());
    PanelArea* panelArea();           // the product places it in its layout
    QWidget* romsMissingView();       // shown by the shell in place of the faceplate
    void setFaceplate(QWidget*, shell::HitMap, std::function<double()> scale);
    // A faceplate drawn at an origin in its widget, with presses the product
    // takes first (the TI card reader's tap).
    struct FaceplateGeometry {
        std::function<double()> scale;                          // logical pixels per hit-map unit
        std::function<QPointF()> origin = {};                   // the hit map's (0, 0) in the widget; none: (0, 0)
        std::function<bool(double x, double y)> productFirst = {};   // a press the product takes, in hit-map units
    };
    void setFaceplate(QWidget*, shell::HitMap, FaceplateGeometry);
    void addBarControl(shell::BarGroup, QWidget*);   // at the end of the group
    using Factory = std::function<QWidget*(const sessions::Value& entry, QWidget* parent)>;
    void registerMediaControls(std::string mediumKind, Factory);   // the library's medium kinds; the TI card
    void registerPanel(std::string kind, std::function<QWidget*(QWidget* parent)>);   // the library's paper panel by default
    void setChoosers(ShellChoosers);
    // The product's chrome (its app/ Chrome, alive as long as the shell):
    // the paper panel in it, and More a pill of it where the product's bar
    // has pills (ChromeSizes::barPills), else the bar's own style.
    void setChrome(const shell::Chrome&);
    const shell::Chrome* chrome() const { return chrome_; }   // nullptr until setChrome

    // What the shell shows now (the tests, the scenarios).
    const shell::ShellInputs& inputs() const { return inputs_; }
    const shell::ShellProduct& product() const { return product_; }
    const shell::DialogSpec& dialogSpec() const { return spec_; }
    bool loadingShown() const;
    shell::NoticeQueue& notices() { return noticeQueue_; }
    ShellSettingsDialog* settingsDialog() const { return settings_; }   // of a product without pages
    ShellSettingsWindow* settingsWindow() const { return settingsWindow_; }   // of one with pages
    // Whether the Settings are open, for the host that gives their states.
    bool settingsShown() const;
    // What the row "section.key" of the Settings window shows besides its
    // setting: a Status row's, or why a setting cannot be changed now.
    void setSettingState(const std::string& row, shell::SettingState);
    SessionHost& host() { return host_; }
    QMainWindow& window() { return window_; }

    // An item of a menu or a picker chosen: its command, or the shell's
    // action, or the product's.
    void choose(const shell::MenuItem&);
    // The items of the submenu `id` as a pop-up at a point of the screen (the
    // product's own way to them: the TI's cue card area).
    void popUp(const std::string& id, const QPoint& at);
    // A command the shell sends: its refusal becomes a notice or a question.
    void sendChecked(const sessions::CommandName&, sessions::Value args);
    void openSettings();
    void openAbout();
    void loadPreset();
    void openHelp();
    void showAppLog();
    // Name & Save of a media place: the media components' dialog with the
    // product's prompt for the place (shell::nameAndSavePrompt). The bar's
    // slot buttons, the place's submenu and a product's media control use it.
    void nameAndSave(const std::string& place);
    // The folder a setting stands for now; empty: there is no such setting.
    std::string folderInUse(const std::string& section, const std::string& key) const;
    // The start folder of a file dialog of `kind` (settings section [folders]).
    QString startFolder(const std::string& kind) const;
    void rememberFolder(const std::string& kind, const QString& file);
    const ShellChoosers& choosers() const { return choosers_; }
    // The program flows (File ▸ Load Program…, an opened program file) where the product has a program loader, else null.
    ProgramLoading* programLoading() const { return programs_; }
    // The paper in its own window again where [window] paper-own-window
    // says so (at the main window's first show).
    void restorePaperWindow();

protected:
    // The main window shown (the paper's own window again, as last time)
    // and closed (the paper's window goes with it).
    bool eventFilter(QObject*, QEvent*) override;

private:
    void refresh();
    // After the event loop's turn: a widget whose signal led here (a menu, a
    // control of the bar) is not deleted inside its own signal.
    void refreshLater();
    void refreshLoading();
    void showNotice();
    void message(const sessions::Message&);
    void askPresetList();

    QMainWindow& window_;
    SessionHost& host_;
    shell::ShellProduct product_;
    shell::DialogSpec spec_;
    ShellOptions options_;
    ShellChoosers choosers_;
    shell::ShellInputs inputs_;
    std::vector<shell::Menu> menus_;
    shell::LoadingRule loading_;
    shell::NoticeQueue noticeQueue_;

    ShellMenus* menuBar_;
    ShellControlBar* bar_;
    PanelArea* panels_;
    QWidget* romsMissing_;
    ShellLoading* loadingView_ = nullptr;
    ShellNotices* noticeView_;
    ShellSettingsDialog* settings_ = nullptr;
    ShellSettingsWindow* settingsWindow_ = nullptr;
    ShellAbout* about_ = nullptr;
    ProgramLoading* programs_ = nullptr;   // a product with a program loader
    QWidget* faceplate_ = nullptr;
    FaceplateInput* faceplateInput_ = nullptr;
    shell::HitMap hitMap_;
    std::function<double()> scale_;
    std::function<QPointF()> origin_;
    QTimer* loadingTimer_;
    QTimer* refreshTimer_;
    std::string runningModel_;
    bool shownOnce_ = false;
    const shell::Chrome* chrome_ = nullptr;
};

} // namespace calcu::qt6
