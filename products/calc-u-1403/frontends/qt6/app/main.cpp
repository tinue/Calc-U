#include <QCommandLineParser>
#include <optional>

#include "HarnessProduct.hpp"
#include "MainWindow.hpp"
#include "Version.h"
#include "opening/OpenRequest.hpp"
#include "qt6/DapHost.hpp"
#include "qt6/DesktopApp.hpp"
#include "qt6/FileOpening.hpp"
#include "qt6/HeadlessServe.hpp"
#ifdef CALCU_ATTACH
#include <memory>
#include "harness/Product.hpp"
#endif

int main(int argc, char** argv) {
    // `--serve`: the harness on the bundled files, no window (qt6/HeadlessServe).
    if (const std::optional<int> served =
            calcu::qt6::serveIfAsked(argc, argv, c1403::makeHarnessProduct, QStringLiteral("calc-u-1403")))
        return *served;
    calcu::qt6::DesktopApp app("Calc-U-1403", APP_VERSION, APP_BUILD_ID, argc, argv);

    QCommandLineParser parser;
    calcu::qt6::DapHost::addRunPortOption(parser);
    calcu::qt6::DesktopApp::addCommonOptions(parser);
    // parse(), not process(): a normal launch must survive whatever extra
    // arguments macOS or an IDE add (`-NSDocumentRevisionsDebugMode YES`).
    (void)parser.parse(QCoreApplication::arguments());

    MainWindow window;
    window.controller()->dapHost().applyRunPortOption(parser);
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
