#include "MachineController.hpp"

#include <utility>

#include "AppPaths.hpp"
#include "Product1403.hpp"
#include "roms/Bundle.hpp"
#include "sessions/LibraryTopics.hpp"
#include "shell/HostAppLog.hpp"
#include "typing/TypingTopics.hpp"

namespace sessions = calcu::sessions;

MachineController::MachineController(QObject* parent) : QObject(parent) {
    calcu::shell::HostSettings& settings = AppPaths::folders().settings();   // opened at the first use
    // The ROM lookup first: a model without all its files does not run, and
    // with none that runs the topic roms-missing names the files.
    c1403::AppSetup1403 setup;
    setup.roms = c1403::lookUpRoms(calcu::roms::DirectoryBundle(calcu::qt6::toFsPath(AppPaths::romsDir())));
    setup.settings = &settings.file();
    setup.paths = &settings.paths();
    setup.examplesFolder = calcu::qt6::toFsPath(AppPaths::examplesDir()).string();
    // The settings dialog reads and writes the product's file through the
    // session (the shell's SettingsPart).
    calcu::shell::HostSessionSetup host;
    host.settings = &settings;
    host.appLog = &calcu::shell::hostAppLog();
    host.appLogLevel = calcu::shell::hostAppLogLevelOfRun();
    sessions::HostServices services;
    services.offered = {sessions::HostService::ClipboardText, sessions::HostService::OpenUrl};
    services.clipboardInSteps = true;
    m_session = std::make_unique<calcu::qt6::ProductHost<c1403::AppPart1403>>(
        c1403::make1403Session(std::move(setup), std::move(host)), std::move(services));
}

// The session closes first (the parts' closing): no message goes out after it.
MachineController::~MachineController() { m_session.reset(); }

void MachineController::hostKeyDown(const calcu::typing::HostKeyEvent& e) {
    host().send(calcu::typing::kHostKeyDown, calcu::typing::toValue(e));
}
void MachineController::hostKeyUp(const std::string& physical) {
    host().send(calcu::typing::kHostKeyUp, sessions::Value::object({{"physical", physical}}));
}
void MachineController::hostText(const std::string& utf8) {
    host().send(calcu::typing::kHostText, sessions::Value::object({{"text", utf8}}));
}
void MachineController::focusLost() { host().send(calcu::typing::kFocusLost); }

const calcu::machine::DisplayOutput* MachineController::display() const {
    const auto* d = state<sessions::DisplayState>(sessions::kDisplayTopic);
    return d ? &d->output : nullptr;
}
