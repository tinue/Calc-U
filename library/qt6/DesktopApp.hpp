#pragma once
#include "opening/OpenRequest.hpp"
#include "qt6/FileOpening.hpp"
#include <QApplication>
#include <QString>
#include <functional>
#include <optional>
#include <string>

class QCommandLineParser;

namespace calcu::harness {
class HarnessProduct;
}
namespace calcu::parts {
class LibraryParts;
}

// The start of a product's Qt6 app, the same for every product: the app log
// before Qt's first message, the macOS host settings, the application with
// the filter that keeps the files of Open With until the window takes them
// and, but on macOS, the window icon. The product's main() makes it first,
// then its window, and ends with run().

namespace calcu::qt6 {

class SessionHost;

class DesktopApp {
public:
    // `argc` and `argv` live as long as main(); the app log reads
    // `--app-log-level` from them before Qt.
    DesktopApp(const std::string& productName, const std::string& version, const std::string& build, int& argc,
               char** argv);
    DesktopApp(const DesktopApp&) = delete;
    DesktopApp& operator=(const DesktopApp&) = delete;

    QApplication& app() { return app_; }

    // The options every app declares, so that parse() takes them:
    // `--app-log-level` (read by the app log before Qt) and, in builds with
    // CALCU_ATTACH, `--attach-port`.
    static void addCommonOptions(QCommandLineParser& parser);
    // Harness attach on the port of `--attach-port` (else 59059), in builds
    // with CALCU_ATTACH; the window runs on without it (a warning in the app
    // log).
    static void openAttach(SessionHost& host, harness::HarnessProduct& product, parts::LibraryParts& parts);

    // The event loop. Open With hands its files to `open` from the start of
    // it (the ones kept so far at once), then `startFile` (the file named
    // at the start) is opened; none are taken after it.
    int run(const std::function<void(const QString&, opening::Way)>& open, std::optional<QString> startFile = {});

private:
    struct Prepared {
        Prepared(const std::string& productName, const std::string& version, const std::string& build, int argc,
                 char** argv);
    };
    Prepared prepared_;   // before QApplication
    QApplication app_;
    FileOpenFilter fileOpen_;
};

} // namespace calcu::qt6
