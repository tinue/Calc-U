#include "qt6/DesktopApp.hpp"

#include "qt6/AppLogSink.hpp"
#include "qt6/MacHost.hpp"
#include "qt6/SessionHost.hpp"
#include "shell/HostAppLog.hpp"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>

namespace calcu::qt6 {

DesktopApp::Prepared::Prepared(const std::string& productName, const std::string& version, const std::string& build,
                               int argc, char** argv) {
    installAppLog(productName, version, build, argc, argv);
#ifdef __APPLE__
    macDisableWindowRestoration();   // the app restores nothing: no reopen prompt (it deadlocks a startup preset)
    macDisablePressAndHold();        // held letters stay held keys
    macKeepTimersPrecise();          // real-time pace in the background
#endif
}

DesktopApp::DesktopApp(const std::string& productName, const std::string& version, const std::string& build,
                       int& argc, char** argv)
    : prepared_(productName, version, build, argc, argv), app_(argc, argv) {
    app_.installEventFilter(&fileOpen_);
    // The running window's icon on Linux and Windows (the .desktop file's
    // Icon= covers only the launcher); on macOS it would replace the
    // bundle's system-masked Dock icon with this full-bleed PNG.
#ifndef __APPLE__
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/app/icon.png")));
#endif
    // The window's application ID on Wayland: exactly the .desktop file's
    // name (calc-u-1600.desktop), so a taskbar finds its icon and entry
    // without guessing from the program's name.
    QGuiApplication::setDesktopFileName(QString::fromStdString(productName).toLower());
}

void DesktopApp::addCommonOptions(QCommandLineParser& parser) {
    parser.addOption(QCommandLineOption(QStringLiteral("app-log-level"),
                                        QStringLiteral("The app log's level for this run: error, warn, info or debug."),
                                        QStringLiteral("level")));
#ifdef CALCU_ATTACH
    // Development and test builds offer harness attach (`--attach-port N`,
    // else 59059; 0: the system picks).
    parser.addOption(QCommandLineOption(QStringLiteral("attach-port"),
                                        QStringLiteral("Harness attach on 127.0.0.1:<port> (0: any)."),
                                        QStringLiteral("port")));
#endif
}

void DesktopApp::openAttach(SessionHost& host, harness::HarnessProduct& product, parts::LibraryParts& parts) {
    const std::string problem =
        host.openAttach(product, SessionHost::attachPortFrom(QCoreApplication::arguments()), parts);
    if (!problem.empty()) shell::hostAppLog().warn("The harness attach is not open: " + problem);
}

int DesktopApp::run(const std::function<void(const QString&, opening::Way)>& open, std::optional<QString> startFile) {
    fileOpen_.setHandler([open](const QString& path) { open(path, opening::Way::OpenWith); });
    // The session keeps the start file until the start is over.
    if (startFile) open(*startFile, opening::Way::Start);
    const int result = QApplication::exec();
    fileOpen_.setHandler({});
    return result;
}

} // namespace calcu::qt6
