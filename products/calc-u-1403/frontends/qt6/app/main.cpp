#include <QCommandLineParser>
#include <optional>
#include <string>

#include "MainWindow.hpp"
#include "Version.h"
#include "opening/OpenRequest.hpp"
#include "qt6/DapHost.hpp"
#include "qt6/DesktopApp.hpp"
#include "qt6/FileOpening.hpp"
#include "shell/HostAppLog.hpp"
#ifdef CALCU_ATTACH
#include <memory>
#include "HarnessProduct.hpp"
#include "harness/Product.hpp"
#endif

int main(int argc, char** argv) {
    calcu::qt6::DesktopApp app("Calc-U-1403", APP_VERSION, APP_BUILD_ID, argc, argv);

    QCommandLineParser parser;
    const QCommandLineOption dapOption(QStringLiteral("dap"),
                                       QStringLiteral("Accept a debugger on 127.0.0.1:<port> for this run (Settings unchanged)."),
                                       QStringLiteral("port"));
    parser.addOption(dapOption);
    calcu::qt6::DesktopApp::addCommonOptions(parser);
    // parse(), not process(): a normal launch must survive whatever extra
    // arguments macOS or an IDE add (`-NSDocumentRevisionsDebugMode YES`).
    (void)parser.parse(QCoreApplication::arguments());

    MainWindow window;
    // --dap <port> for this run; a port out of range is said in the app log
    // (which shows on standard error too) and in a notice, and the server is off.
    if (parser.isSet(dapOption)) {
        bool number = false;
        long port = parser.value(dapOption).toLong(&number);
        if (!number) port = -1;
        if (const std::optional<std::string> refused = window.controller()->dapHost().setRunPort(port))
            calcu::shell::hostAppLog().warn("--dap " + std::to_string(port) + ": " + *refused);
    }
    window.show();
#ifdef CALCU_ATTACH
    std::unique_ptr<calcu::harness::HarnessProduct> attachProduct = c1403::makeHarnessProduct();
    calcu::qt6::DesktopApp::openAttach(window.host(), *attachProduct, window.controller()->app().libraryParts());
#endif
    window.start();
    // The last argument that names a file is opened.
    return app.run([&window](const QString& path, calcu::opening::Way way) { window.openFile(path, way); },
                   calcu::qt6::startFile(QCoreApplication::arguments()));
}
