#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>
#include <cstdio>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "qt6/DapHost.hpp"
#include "AppPaths.hpp"
#include "AppSettings.hpp"
#include "MainWindow.hpp"
#include "MachineController.hpp"
#include "opening/OpenRequest.hpp"
#include "Version.h"
#include "qt6/DesktopApp.hpp"
#include "qt6/FileOpening.hpp"
#include "shell/HostAppLog.hpp"
#ifdef CALCU_ATTACH
#include "app/HarnessProduct.hpp"
#include "harness/Product.hpp"
#include "screenshots/PacingProbe.hpp"
#include "screenshots/ShotRunner.hpp"
#include "screenshots/ShotScenario.hpp"
#include <memory>
#endif

int main(int argc, char** argv) {
    calcu::qt6::DesktopApp desktop("Calc-U-1600", APP_VERSION, APP_BUILD_ID, argc, argv);

    QCommandLineParser parser;
    const QCommandLineOption dapOption(QStringLiteral("dap"),
                                       QStringLiteral("Accept a debugger on 127.0.0.1:<port> for this run (Settings unchanged)."),
                                       QStringLiteral("port"));
    parser.addOption(dapOption);
    calcu::qt6::DesktopApp::addCommonOptions(parser);
#ifdef CALCU_ATTACH
    // The screenshot scenarios and the pacing probe are clients of harness
    // attach in this process.
    // Scripted screenshots (docs/developer/screenshots/README.md): play a
    // scenario, write its images, quit with 0 (all written) or 1 (any failed).
    const QCommandLineOption shotsOption(QStringLiteral("shots"),
                                         QStringLiteral("Run a screenshot scenario (*.shots.yaml), then quit."),
                                         QStringLiteral("scenario"));
    const QCommandLineOption shotsOutOption(QStringLiteral("shots-out"),
                                            QStringLiteral("Write the images here instead of the scenario's 'out:'."),
                                            QStringLiteral("dir"));
    const QCommandLineOption shotsOnlyOption(QStringLiteral("shots-only"),
                                             QStringLiteral("Only run these shots (comma-separated names)."),
                                             QStringLiteral("names"));
    const QCommandLineOption shotsFailFastOption(QStringLiteral("shots-fail-fast"),
                                                 QStringLiteral("Stop at the first failing shot."));
    const QCommandLineOption pacingProbeOption(QStringLiteral("pacing-probe"),
                                               QStringLiteral("Test hook: check the pacing over <s> seconds, then quit."),
                                               QStringLiteral("s"));
    parser.addOptions({shotsOption, shotsOutOption, shotsOnlyOption, shotsFailFastOption, pacingProbeOption});
#endif
    // parse(), not process(): a normal launch must survive whatever extra
    // arguments macOS or an IDE add (`-NSDocumentRevisionsDebugMode YES`).
    const bool parsed = parser.parse(QCoreApplication::arguments());

    // --dap <port> for this run; a port out of range is
    // said in the app log (which shows on standard error too) and in a
    // notice, and the server is off.
    std::optional<long> dapPort;
    if (parser.isSet(dapOption)) {
        bool number = false;
        const long port = parser.value(dapOption).toLong(&number);
        dapPort = number ? port : -1;
    }
    const auto applyDapPort = [&dapPort](MachineController* controller) {
        if (!dapPort || !controller) return;
        if (const std::optional<std::string> refused = controller->dapHost().setRunPort(*dapPort))
            calcu::shell::hostAppLog().warn("--dap " + std::to_string(*dapPort) + ": " + *refused);
    };

#ifdef CALCU_ATTACH
    const bool shots = parser.isSet(shotsOption);
    const bool probe = parser.isSet(pacingProbeOption);
#else
    const bool shots = false;
    const bool probe = false;
#endif
    if (!shots && !probe) {
        MainWindow window;
        applyDapPort(window.controller());
        window.show();
#ifdef CALCU_ATTACH
        std::unique_ptr<calcu::harness::HarnessProduct> attachProduct = cu1600::makeHarnessProduct();
        calcu::qt6::DesktopApp::openAttach(window.host(), *attachProduct, window.controller()->app().libraryParts());
#endif
        window.start();
        // The last argument that names a file is opened.
        return desktop.run([&window](const QString& path, calcu::opening::Way way) { window.openFile(path, way); },
                           calcu::qt6::startFile(QCoreApplication::arguments()));
    }

#ifdef CALCU_ATTACH
    if (!parsed) {
        std::fprintf(stderr, "[shots] %s\n", qPrintable(parser.errorText()));
        return 2;
    }
    // A throwaway home and settings folder: the user's own settings
    // (startup presets, last model, folders) and saved media must not show
    // up in the images, and the run must not change them.
    QTemporaryDir isolated;
    if (!isolated.isValid()) {
        std::fprintf(stderr, "[shots] could not create a temporary directory\n");
        return 2;
    }
    calcu::settings::HostDirs shotDirs;
    shotDirs.frontend = calcu::settings::FrontendKind::Qt6;
    shotDirs.home = isolated.filePath(QStringLiteral("home")).toStdString();
    shotDirs.settingsBase = isolated.filePath(QStringLiteral("settings")).toStdString();
    AppPaths::useHostDirs(shotDirs);
    if (probe) AppSettings::setStartupModelPreference(QStringLiteral("PC-1600"));   // the probe runs on a PC-1600

    ShotScenario scenario;
    QString error;
    if (shots && !parseShotScenario(parser.value(shotsOption), &scenario, &error)) {
        std::fprintf(stderr, "[shots] %s\n", qPrintable(error));
        return 2;
    }
    // Qt's own file/color dialogs are widgets the script can capture and
    // close; the native ones are not.
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);

    MainWindow window;
    applyDapPort(window.controller());   // a server to attach a client to (the Debugger check scenario)
    // Attach on a port the system picks, for the client in this process.
    std::unique_ptr<calcu::harness::HarnessProduct> attachProduct = cu1600::makeHarnessProduct();
    const std::string problem = window.host().openAttach(
        *attachProduct, 0,
        window.controller()->app().libraryParts());
    if (!problem.empty()) {
        std::fprintf(stderr, "[shots] attach: %s\n", problem.c_str());
        return 2;
    }
    window.show();
    window.start();
    if (probe) return runPacingProbe(desktop.app(), window, window.host().attachPort(), parser.value(pacingProbeOption).toDouble());

    ShotRunner::Options options;
    options.outDirOverride = parser.value(shotsOutOption);
    if (parser.isSet(shotsOnlyOption))
        options.only = parser.value(shotsOnlyOption).split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (QString& name : options.only) name = name.trimmed();
    options.failFast = parser.isSet(shotsFailFastOption);
    ShotRunner runner(&window, scenario, options, window.host().attachPort());
    QObject::connect(&runner, &ShotRunner::finished, &desktop.app(), &QCoreApplication::exit);
    runner.start();
    return desktop.app().exec();
#else
    (void)parsed;
    return 0;
#endif
}
