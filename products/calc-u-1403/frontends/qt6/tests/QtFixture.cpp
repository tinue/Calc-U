#include "QtFixture.hpp"

#include "AppPaths.hpp"
#include "control/ControlState.hpp"
#include "qt6/Shell.hpp"
#include "sessions/LibraryTopics.hpp"
#include "shell/Inputs.hpp"
#include "shell/ObjectNames.hpp"

#include <QAction>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QMenuBar>
#include <QTemporaryDir>
#include <QThread>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <variant>

namespace qtfixture {

namespace fs = std::filesystem;

namespace {

const fs::path kProduct = CALCU1403_DIR;

QTemporaryDir& tempDir() {
    static QTemporaryDir dir;
    return dir;
}

void setupProcess() {
    static bool done = false;
    if (done) return;
    done = true;
    const fs::path root = tempDir().path().toStdString();
    const fs::path roms = root / "roms";
    fs::create_directories(roms);
    if (!romsMissingRun())
        for (const auto& f : fs::directory_iterator(kProduct / "roms"))
            if (f.is_regular_file() && f.path().extension() == ".bin") fs::copy_file(f.path(), roms / f.path().filename());
    calcu::settings::HostDirs dirs;
    dirs.frontend = calcu::settings::FrontendKind::Qt6;
    dirs.home = (root / "home").generic_string();
    dirs.settingsBase = (root / "settings").generic_string();
    fs::create_directories(dirs.home);
    AppPaths::useHostDirs(dirs);
    AppPaths::useBundleDirs(QString::fromStdString(roms.generic_string()),
                            QString::fromStdString((kProduct / "examples").generic_string()));
}

} // namespace

bool romsPresent() { return fs::exists(kProduct / "roms/PC1403-INTROM.bin"); }
bool romsMissingRun() { return std::getenv("CALCU1403_QT_ROMS_MISSING") != nullptr; }

Fixture::Fixture(const char* startupModel, bool started) {
    setupProcess();
    AppPaths::folders().file().set("startup", "model", startupModel);
    window = std::make_unique<MainWindow>();
    calcu::qt6::ShellChoosers c;
    c.file = [this](QWidget*, const QString& title, const QString&, const QString&) {
        fileAsks.push_back(title);
        return fileAnswer;
    };
    c.folder = [](QWidget*, const QString&, const QString&) { return QString(); };
    c.openUrl = [this](const QUrl& u) {
        opened.push_back(u);
        return true;
    };
    c.clipboardText = [] { return QStringLiteral("PRINT 1"); };
    window->shell().setChoosers(std::move(c));
    window->resize(900, 700);
    window->show();
    window->start();
    if (started) waitFor([this] { return !model().empty() && !busy(); }, 30000);
}

Fixture::~Fixture() {
    window.reset();
    run(10);
}

void Fixture::run(int ms) {
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QThread::msleep(1);
    }
}

bool Fixture::waitFor(const std::function<bool()>& done, int ms) {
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

bool Fixture::busy() {
    return calcu::shell::busyOf(window->host().value(calcu::sessions::kBusyTopic)).operationRuns;
}

calcu::sessions::ReplyMessage Fixture::command(const std::string& name, calcu::sessions::Value args) {
    std::optional<calcu::sessions::ReplyMessage> got;
    window->host().send(calcu::sessions::CommandName{name}, std::move(args),
                        [&got](const calcu::sessions::ReplyMessage& r) { got = r; });
    waitFor([&got] { return got.has_value(); }, 60000);
    waitFor([this] { return !busy(); }, 60000);
    run(50);
    return got ? *got : calcu::sessions::ReplyMessage{};
}

QAction* Fixture::action(const std::string& itemId) const {
    return window->menuBar()->findChild<QAction*>(QString::fromStdString(calcu::shell::names::item(itemId)));
}

std::string Fixture::model() {
    return calcu::shell::read::text(window->host().value(calcu::control::kControlStateTopic), "model");
}

calcu::harness::DisplayText Fixture::display() {
    const calcu::machine::DisplayOutput* d = window->controller()->display();
    calcu::machine::Machine* m = window->controller()->session().machineSession().machine();
    if (!d || !m) return {};
    const auto* frame = std::get_if<calcu::machine::DotMatrixFrame>(&d->frame);
    if (!frame) return {};
    calcu::harness::DisplayText t = calcu::harness::readDotMatrix(*frame, window->controller()->app().displayFont(),
                                                                  d->indicators, m->descriptor().display.indicators);
    t.on = d->on;
    return t;
}

bool Fixture::displayShows(const std::string& text) {
    for (const auto& row : display().rows)
        if (row.find(text) != std::string::npos) return true;
    return false;
}

} // namespace qtfixture
