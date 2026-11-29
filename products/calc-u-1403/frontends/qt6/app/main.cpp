#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>

#include "MainWindow.hpp"
#include "Version.h"
#include "opening/OpenRequest.hpp"
#include "qt6/AppLogSink.hpp"
#include "qt6/FileOpening.hpp"
#include "qt6/MacHost.hpp"
#include "shell/HostAppLog.hpp"
#ifdef CALCU_ATTACH
#include <memory>
#include "HarnessProduct.hpp"
#include "harness/Product.hpp"
#endif

int main(int argc, char** argv) {
    calcu::qt6::installAppLog("Calc-U-1403", APP_VERSION, APP_BUILD_ID, argc, argv);
#ifdef __APPLE__
    calcu::qt6::macDisableWindowRestoration(); // the restore prompt deadlocks the startup preset
    calcu::qt6::macDisablePressAndHold();      // held letters stay held keys
    calcu::qt6::macKeepTimersPrecise();        // real-time pace in the background
#endif
    QApplication app(argc, argv);
    calcu::qt6::FileOpenFilter fileOpen;
    app.installEventFilter(&fileOpen);
    // The running window's icon on Linux and Windows; on macOS the bundle's
    // system-masked icon stays.
#ifndef __APPLE__
    app.setWindowIcon(QIcon(":/app/icon.png"));
#endif

    QCommandLineParser parser;
    // Read by installAppLog before Qt; declared so that parse() takes it.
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
    // parse(), not process(): a normal launch must survive whatever extra
    // arguments macOS or an IDE add (`-NSDocumentRevisionsDebugMode YES`).
    (void)parser.parse(QCoreApplication::arguments());

    MainWindow window;
    window.show();
#ifdef CALCU_ATTACH
    std::unique_ptr<calcu::harness::HarnessProduct> attachProduct = c1403::makeHarnessProduct();
    // The window runs on without the harness attach.
    const std::string attachProblem =
        window.host().openAttach(*attachProduct, calcu::qt6::SessionHost::attachPortFrom(QCoreApplication::arguments()),
                                 window.controller()->app().libraryParts());
    if (!attachProblem.empty()) calcu::shell::hostAppLog().warn("The harness attach is not open: " + attachProblem);
#endif
    window.start();
    fileOpen.setHandler([&window](const QString& path) { window.openFile(path, calcu::opening::Way::OpenWith); });
    // The last argument that names a file is opened; the session keeps it until the start is over.
    if (const auto start = calcu::qt6::startFile(QCoreApplication::arguments()))
        window.openFile(*start, calcu::opening::Way::Start);
    const int result = app.exec();
    fileOpen.setHandler({});
    return result;
}
