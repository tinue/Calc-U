#pragma once
#include <QMainWindow>
#include <QString>
#include <memory>

#include "MachineController.hpp"
#include "opening/OpenRequest.hpp"
#include "qt6/HostKeys.hpp"
#include "qt6/Shell.hpp"

class QKeyEvent;
class QCloseEvent;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
namespace calcu::qt6 {
class DotMatrixLcd;
class FaceplateView;
class PanelArea;
}

// The window of Calc-U-1403: a QMainWindow put together from the Qt6
// component set's shell (calcu::qt6::Shell) over the session host of
// MachineController. The shell draws the menus, the control bar, the
// settings and About dialogs, the notices, "Loading…", "ROMs missing" and
// the panel area from the session's topics, and the pointer on the
// faceplate (the hit map of app/ShellProduct1403). The window keeps the
// product's: the layout (the faceplate, below it the bar, below it the
// panel area), the PC-1403H's art and LCD (the library's FaceplateView and
// DotMatrixLcd on app/'s layouts), the host keys and the input method, the
// drop and Open With.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    // The session starts: after the window is up.
    void start();

    calcu::qt6::Shell& shell() { return *m_shell; }
    calcu::qt6::SessionHost& host() { return m_controller->host(); }
    MachineController* controller() const { return m_controller.get(); }
    calcu::qt6::FaceplateView* faceplate() const { return m_faceplate; }
    calcu::qt6::DotMatrixLcd* lcd() const { return m_lcd; }

    // A file to open: a drop, Open With (the Dock icon, Finder), the file
    // named at the start. Sent as the session's `open` with the way it
    // came; a refusal is the session's notice.
    void openFile(const QString& path, calcu::opening::Way way);
    // The panel area is shown (the view rule gives it room and it has a panel).
    bool panelsShown() const;

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void inputMethodEvent(QInputMethodEvent* event) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;
    void changeEvent(QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    std::unique_ptr<MachineController> m_controller;
    calcu::qt6::Shell* m_shell = nullptr;
    calcu::qt6::FaceplateView* m_faceplate = nullptr;
    calcu::qt6::DotMatrixLcd* m_lcd = nullptr;   // the faceplate's child
    calcu::qt6::PanelArea* m_panels = nullptr;

    calcu::shell::ShellProduct product();
    void onTopic(const QString& topic);
    // The library's view rule (shell::view on app/'s chrome): the panel
    // area below the faceplate where the room below takes it and the
    // control state lists a panel, else the calculator alone.
    void applyView();
    // The bar below the faceplate, fitted to the art's width
    // (shell::barFit, Shell::fitBar).
    void fitBar();

    // Host keys: the keys held down, so each key-up pairs with its
    // host-key-down.
    calcu::qt6::HostKeys m_hostKeys;
    QMetaObject::Connection m_focusChanged;
    void releaseHeldKeys();
};
