#include "MainWindow.hpp"
#include "EmulatorController.hpp"
#include "TIChrome.hpp"
#include "TIFileKinds.hpp"
#include "Version.h"
#include "shell/HostAppLog.hpp"
#include "qt6/ChromeStyle.hpp"
#include "qt6/DesktopApp.hpp"
#include "qt6/FileOpening.hpp"
#include "qt6/SessionHost.hpp"
#include <QApplication>
#include <QPalette>
#include <QStyleFactory>
#include <QTimer>
#include <cstdio>
#include <memory>
#ifdef CALCU_ATTACH
#include "HarnessProduct.hpp"
#include "harness/Product.hpp"
#include "qt6/PacingProbe.hpp"
#include <cmath>
#endif

namespace {

/// The Swift app is always dark (preferredColorScheme(.dark)); so is this,
/// in app/'s chrome (TIChrome).
void applyDarkPalette(QApplication& app) {
    namespace ch = cu59::chrome;
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    const calcu::shell::ChromeColours& c = cu59::tiChrome().light;
    const auto q = [](const calcu::shell::Colour& x) { return calcu::qt6::chrome::qcolour(x); };
    QPalette p;
    p.setColor(QPalette::Window, q(c.named(ch::kDialog)));
    p.setColor(QPalette::WindowText, q(c.text));
    p.setColor(QPalette::Base, q(c.named(ch::kField)));
    p.setColor(QPalette::AlternateBase, q(c.named(ch::kAlternate)));
    p.setColor(QPalette::Text, q(c.text));
    p.setColor(QPalette::Button, q(c.named(ch::kButton)));
    p.setColor(QPalette::ButtonText, q(c.text));
    p.setColor(QPalette::Highlight, q(c.named(ch::kHighlight)));
    p.setColor(QPalette::HighlightedText, q(c.text));
    p.setColor(QPalette::ToolTipBase, q(c.named(ch::kButton)));
    p.setColor(QPalette::ToolTipText, q(c.text));
    p.setColor(QPalette::Disabled, QPalette::Text, q(c.text.withAlpha(0.5)));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, q(c.text.withAlpha(0.5)));
    app.setPalette(p);
}

#ifdef CALCU_ATTACH
// --pacing-probe <s>: the library's measurement through attach
// (qt6::runPacingProbe); its lines, and exit 0 when the emulated time grew
// by the wall time within the pacing bound (the TI-59's slice, 20 ms) plus
// one host call, else 1.
int runPacingProbe(QApplication& app, std::uint16_t port, double seconds) {
    return calcu::qt6::runPacingProbe(app, port, seconds, [](const calcu::qt6::PacingSample& s) {
        const double w = s.wall;
        const double emulated = s.emulated();
        const double bound = 0.020 + 1.0 / 60;
        const bool ok = s.ticksAfter > s.ticksBefore && std::fabs(emulated - w) <= bound;
        std::printf("ticks: %llu\nseconds: %.6f\nwall: %.6f\nemulated: %.6f\ndifference: %+.6f\nbound: %.6f\n%s\n",
                    s.ticksAfter - s.ticksBefore, s.secondsAfter, w, emulated, emulated - w, bound,
                    ok ? "ok" : "FAIL: emulated time did not keep wall time");
        return ok ? 0 : 1;
    });
}
#endif

} // namespace

int main(int argc, char* argv[]) {
    calcu::qt6::DesktopApp desktop("Calc-U-59", APP_VERSION, APP_BUILD_ID, argc, argv);
    QApplication& app = desktop.app();
    QApplication::setApplicationName(QStringLiteral("Calc-U-59"));
    QApplication::setOrganizationName(QStringLiteral("Calc-U-59"));
    applyDarkPalette(app);

    // Developer option: --grab <file.png> [--after <ms>] saves a screenshot of the
    // window and quits (run with QT_QPA_PLATFORM=offscreen to check rendering
    // without showing a window). The file named at the start: the program's
    // own options and their values taken out, the last argument that does
    // not start with `-` and names an existing file, opened as what it is;
    // the session keeps it until the start has ended.
    QStringList args = QApplication::arguments();
    QString grabPath;
    int grabAfter = 3000;
    double probeSeconds = 0;
    std::vector<std::string> all;
    for (int i = 0; i < args.size(); ++i) {
        all.push_back(args[i].toStdString());
        if (args[i] == QLatin1String("--grab") && i + 1 < args.size()) grabPath = args[i + 1];
#ifdef CALCU_ATTACH
        else if (args[i] == QLatin1String("--pacing-probe") && i + 1 < args.size()) probeSeconds = args[i + 1].toDouble();
#endif
        else if (args[i] == QLatin1String("--after") && i + 1 < args.size()) grabAfter = args[i + 1].toInt();
    }

    // A window even when ROM files are missing: the shell shows which in
    // place of the calculator, and Help and About work.
#ifdef CALCU_ATTACH
    // Harness attach in development and test builds
    // (`--attach-port N`, else 59059; 0: the system picks); the pacing
    // probe is its client in this process. The product outlives the window.
    std::unique_ptr<calcu::harness::HarnessProduct> attachProduct = cu59::makeHarnessProduct();
#endif
    MainWindow window;
#ifdef CALCU_ATTACH
    const std::uint16_t port = probeSeconds > 0 ? 0 : calcu::qt6::SessionHost::attachPortFrom(args);
    const std::string problem = window.host().openAttach(
        *attachProduct, port,
        window.controller().app().libraryParts());
    if (probeSeconds > 0 && !problem.empty()) {
        std::fprintf(stderr, "pacing-probe: attach: %s\n", problem.c_str());
        return 2;
    }
    // The window runs on without the harness attach.
    if (!problem.empty()) calcu::shell::hostAppLog().warn("The harness attach is not open: " + problem);
#endif
    window.show();
    window.start();
#ifdef CALCU_ATTACH
    if (probeSeconds > 0) return runPacingProbe(app, window.host().attachPort(), probeSeconds);
#endif

    if (const auto startFile = calcu::qt6::startFile(cu59::programArguments(all)))
        window.openFile(*startFile, calcu::opening::Way::Start);
    if (!grabPath.isEmpty()) {
        QTimer::singleShot(grabAfter, &window, [&window, grabPath] {
            // The app log's lines go to standard error too, so a script sees why.
            if (!window.grab().save(grabPath)) {
                calcu::shell::hostAppLog().error("--grab: the screenshot cannot be saved to " + grabPath.toStdString() + ".");
                QApplication::exit(1);
                return;
            }
            QApplication::quit();
        });
    }
    // Open With from now on (the start file is opened already).
    return desktop.run([&window](const QString& path, calcu::opening::Way way) { window.openFile(path, way); });
}
