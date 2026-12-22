// The Calc-U-1403 Web engine: the product's factory of the library's app
// session for the library's Web Worker host. All the rest is the library's
// (library/web/glue/: WorkerHost translates the session's messages to the
// page and back; shell/HostSession: the settings file, the shell's
// SettingsPart, the order) and the app layer's (AppPart1403: the library's
// parts on the product's data; WebPart1403: what only the page asks for).
// Built by frontends/web/build.sh (CMake target calcu1403_web) into
// dist/wasm/.
//
// File system (the library's worker writes it before the session is made):
// /bundle the ROM files and the RAM cards (files.json; the ROMs looked up once, here, model by model:
// a model whose files are all good runs), /presets the bundled examples
// (examples/bundle.yaml), /uploads the files the user opened, and
// /persist-calc-u-1403, the persistent file system: the settings file
// (settings/Calc-U-1403/Calc-U-1403.ini) and the save folder (Calc-U-1403/).

#include <filesystem>
#include <memory>
#include <string>

#include "AppPart1403.hpp"
#include "Product1403.hpp"
#include "WebPart1403.hpp"
#include "media/Floppy.hpp"
#include "roms/Bundle.hpp"
#include "shell/HostSession.hpp"
#include "web/glue/Bind.hpp"

namespace {

// The parts of one worker's session and what they need; the session owns it
// (AppSessionSetup::owned) and lets it go first.
struct WebParts {
    calcu::shell::HostSettings settings;
    std::unique_ptr<c1403::AppPart1403> app;
    c1403::WebPart1403 web;
    WebParts(const calcu::settings::HostDirs& dirs, bool firstValues)
        : settings(c1403::settingsDecl(), dirs, std::nullopt, firstValues) {}
};

calcu::web::WebSession makeWebAppSession(const calcu::web::WebStart& start) {
    auto parts = std::make_shared<WebParts>(start.placesDirs(), start.firstValues);
    std::error_code ec;
    std::filesystem::create_directories(start.dirs.saveFolder, ec);

    c1403::AppSetup1403 setup;
    // A model whose ROM files are missing or bad does not start; with none
    // that runs the session starts with no machine and the shell shows the
    // topic `roms-missing` in place of the faceplate.
    setup.roms = c1403::lookUpRoms(calcu::roms::DirectoryBundle(start.bundleDir));
    setup.settings = &parts->settings.file();
    setup.paths = &parts->settings.paths();
    setup.examplesFolder = start.presetsDir;   // the bundle
    setup.mediaFolder = start.bundleDir;   // the disks and the tape: floppies/, cassettes/
    setup.cardsFolder = start.bundleDir;   // the PC-1360's RAM cards, beside the ROMs
    setup.uploadFolder = start.uploadsDir;     // several files of the preset picker's upload
    if (!start.cacheDir.empty()) setup.cacheFolder = start.cacheDir;   // the file cache
    parts->app = std::make_unique<c1403::AppPart1403>(std::move(setup));
    parts->web.bind(*parts->app);

    // The one order (parts::LibraryParts): the library's ControlPart, the
    // shell's part and SettingsPart, the library's parts, the Web part last.
    calcu::shell::HostSessionSetup host;
    host.settings = &parts->settings;
    host.before = {start.shellPart};
    host.after = {&parts->web};
    host.clock = &calcu::web::wallTimeNow;
    host.appLog = start.appLog;
    host.appLogLevel = start.appLogLevel;
    c1403::AppPart1403& app = *parts->app;
    const c1403::WebPart1403& web = parts->web;   // the session owns it
    host.owned = std::move(parts);
    return {calcu::shell::makeHostSession(app, std::move(host)).session,
            [&web](const calcu::sessions::Value&) { return web.shellSetup(); }};
}

} // namespace

CALCU_WEB_PRODUCT(CalcU1403Host, makeWebAppSession)
