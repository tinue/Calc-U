#include "MachineController.hpp"

#include <utility>

#include "AppPaths.hpp"
#include "Product1403.hpp"
#include "qt6/DapHost.hpp"
#include "roms/Bundle.hpp"
#include "shell/HostAppLog.hpp"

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
    setup.hostFolders = true;   // the host drive
    setup.mediaFolder = calcu::qt6::toFsPath(AppPaths::mediaDir()).string();
    setup.cardsFolder = AppPaths::cardsDir().toStdString();
    // The settings dialog reads and writes the product's file through the
    // session (the shell's SettingsPart).
    calcu::shell::HostSessionSetup host;
    host.settings = &settings;
    host.appLog = &calcu::shell::hostAppLog();
    host.appLogLevel = calcu::shell::hostAppLogLevelOfRun();
    sessions::HostServices services;
    // The image clipboard: the paper's Copy (its picture and text). The
    // audio sink: the window's qt6::AudioOutput plays the buzzer.
    services.offered = {sessions::HostService::AudioSink, sessions::HostService::ClipboardText,
                        sessions::HostService::ClipboardImage, sessions::HostService::OpenUrl,
                        sessions::HostService::FolderPicker};
    services.clipboardInSteps = true;
    m_session = std::make_unique<calcu::qt6::ProductHost<c1403::AppPart1403>>(
        c1403::make1403Session(std::move(setup), std::move(host)), std::move(services));
    // The DAP server's socket; the part listens when the settings or --dap say so.
    m_dapHost = std::make_unique<calcu::qt6::DapHost>(this->host(), app().libraryParts().dap());
}

MachineController::~MachineController() {
    // The DAP's socket goes first: no message reaches the part after it.
    m_dapHost->stop();
    // The session closes (the parts' closing): no message goes out after it.
    m_session.reset();
}

void MachineController::start() {
    m_session->start();
    m_dapHost->start();
}
