#pragma once
#include "control/ControlState.hpp"
#include "qt6/SessionHost.hpp"
#include "qt6/Shell.hpp"
#include "sessions/LibraryTopics.hpp"
#include "sessions/Messages.hpp"
#include "settings/Paths.hpp"
#include "shell/Inputs.hpp"
#include "shell/ObjectNames.hpp"

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QMenuBar>
#include <QMimeData>
#include <QMouseEvent>
#include <QSize>
#include <QString>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QWidget>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// The common part of the products' Qt test fixtures: a product's real main
// window (`window`, with host() and shell()), put together from the shell
// over its session, on the real clock, offscreen. The file and folder
// dialogs and the browser are replaced by recorders. The product's fixture
// derives from it, chooses its folders and bundle, makes the window and
// calls open().

namespace calcu::qt6::testing {

// A temporary folder for the whole test process.
inline QTemporaryDir& processTempDir() {
    static QTemporaryDir dir;
    return dir;
}

// Home and settings folders under `root`, the test process's own: the
// user's settings and media stay untouched (and their startup presets out
// of the tests).
inline settings::HostDirs ownHostDirs(const std::filesystem::path& root) {
    settings::HostDirs dirs;
    dirs.frontend = settings::FrontendKind::Qt6;
    dirs.home = (root / "home").generic_string();
    dirs.settingsBase = (root / "settings").generic_string();
    std::filesystem::create_directories(dirs.home);
    return dirs;
}

// The left button pressed or released at `at` of the widget.
inline void click(QWidget* w, QPoint at, bool down) {
    QMouseEvent e(down ? QEvent::MouseButtonPress : QEvent::MouseButtonRelease, QPointF(at), w->mapToGlobal(QPointF(at)),
                  Qt::LeftButton, down ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(w, &e);
}

// The file dragged onto the window and dropped; whether the drag was accepted.
inline bool dropFile(QWidget& window, const QString& path) {
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(path)});
    QDragEnterEvent enter(QPoint(100, 100), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&window, &enter);
    QDropEvent drop(QPointF(100, 100), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&window, &drop);
    return enter.isAccepted();
}

// Hands the next modal dialog to `act` once it shows (null when none came
// within 5 s); from the event loop, so that the dialog's exec() returns
// after `act`.
inline void onNextModal(std::function<void(QWidget*)> act) {
    QTimer::singleShot(50, [act = std::move(act)] {
        for (int i = 0; i < 500; ++i) {
            if (QWidget* m = QApplication::activeModalWidget()) {
                act(m);
                return;
            }
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        }
        act(nullptr);
    });
}

template <class Window> struct WindowFixture {
    // How command() waits after the reply: until no operation runs
    // (`commandWaitsIdle`), then `commandSettleMs` of events.
    WindowFixture(bool commandWaitsIdle, int commandSettleMs)
        : commandWaitsIdle_(commandWaitsIdle), commandSettleMs_(commandSettleMs) {}
    ~WindowFixture() {
        window.reset();
        run(10);
    }
    WindowFixture(const WindowFixture&) = delete;
    WindowFixture& operator=(const WindowFixture&) = delete;

    Window& w() { return *window; }

    // Events for `ms` of wall time (the host's timer calls the session).
    void run(int ms) {
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < ms) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            QThread::msleep(1);
        }
    }
    // Events until `done` or `ms` passed; whether it came.
    bool waitFor(const std::function<bool()>& done, int ms = 10000) {
        QElapsedTimer t;
        t.start();
        while (!done()) {
            if (t.elapsed() > ms) return false;
            QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
            QThread::msleep(1);
        }
        QCoreApplication::processEvents();
        return true;
    }
    bool busy() { return shell::busyOf(window->host().value(sessions::kBusyTopic)).operationRuns; }
    bool waitIdle(int ms = 30000) { return waitFor([this] { return !busy(); }, ms); }
    // A command through the host, waited for (an operation: until it ends).
    sessions::ReplyMessage command(const std::string& name, sessions::Value args = {}) {
        // The handler keeps what it writes into alive: a reply may come late.
        auto got = std::make_shared<std::optional<sessions::ReplyMessage>>();
        window->host().send(sessions::CommandName{name}, std::move(args),
                            [got](const sessions::ReplyMessage& r) { *got = r; });
        waitFor([got] { return got->has_value(); }, 60000);
        if (commandWaitsIdle_) waitFor([this] { return !busy(); }, 60000);
        run(commandSettleMs_);
        return *got ? **got : sessions::ReplyMessage{};
    }
    QAction* action(const std::string& itemId) const {
        return window->menuBar()->template findChild<QAction*>(QString::fromStdString(shell::names::item(itemId)));
    }
    template <class W> W* find(const std::string& name) const {
        return window->template findChild<W*>(QString::fromStdString(name));
    }
    std::string model() {   // the control state's
        return shell::read::text(window->host().value(control::kControlStateTopic), "model");
    }

    std::unique_ptr<Window> window;
    // The replaced dialogs and the browser.
    std::vector<QString> fileAsks, fileStarts, fileFilters, folderAsks, folderStarts;
    QString fileAnswer, folderAnswer;
    std::vector<QUrl> opened;

protected:
    // The window made: the recorders in place of the dialogs and the
    // browser (`clipboardText`: the clipboard's text, where the product
    // pastes), at `size`, shown and started; with `started`, waited for the
    // first control state and the end of the start.
    void open(QSize size, bool started, std::function<QString()> clipboardText = {}) {
        ShellChoosers c;
        c.file = [this](QWidget*, const QString& title, const QString& start, const QString& filter) {
            fileAsks.push_back(title);
            fileStarts.push_back(start);
            fileFilters.push_back(filter);
            return fileAnswer;
        };
        c.folder = [this](QWidget*, const QString& title, const QString& start) {
            folderAsks.push_back(title);
            folderStarts.push_back(start);
            return folderAnswer;
        };
        c.openUrl = [this](const QUrl& u) {
            opened.push_back(u);
            return true;
        };
        if (clipboardText) c.clipboardText = std::move(clipboardText);
        window->shell().setChoosers(std::move(c));
        window->resize(size);
        window->show();
        window->start();
        if (started) waitFor([this] { return !model().empty() && !busy(); }, 30000);
    }

private:
    bool commandWaitsIdle_;
    int commandSettleMs_;
};

} // namespace calcu::qt6::testing
