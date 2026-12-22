#pragma once
// The product's app session as a GUI hosts it, for the tests of the SC61860
// models: on the source tree's ROMs, cards and examples, settings that are
// never read or written, started on a model of this family.
#include <memory>
#include <string>
#include <utility>

#include "Test1403.hpp"
#include "app/AppPaths.hpp"
#include "app/Settings.hpp"
#include "app/SharpAppPart.hpp"
#include "app/SharpWebPart.hpp"
#include "media/SourceTreeMedia.hpp"
#include "sessions/AppSession.hpp"
#include "settings/HostDirs.hpp"
#include "settings/SettingsFile.hpp"
#include "shell/HostSession.hpp"

namespace c1403::test {

struct App1403 {
    calcu::settings::SettingsFile settings = calcu::settings::SettingsFile::defaultsOnly(cu1600::settingsDecl());
    cu1600::Settings typed{settings};
    std::unique_ptr<cu1600::AppPaths> paths;
    std::shared_ptr<cu1600::SharpAppPart> part;
    std::unique_ptr<cu1600::SharpWebPart> web;   // the Web page's requests, natively
    calcu::sessions::ProductSession<cu1600::SharpAppPart> app;

    // `model`: [startup] model; `startupPresets`: the bundled ones run at the start.
    App1403(const std::string& model, bool hostFolders, bool startupPresets, calcu::shell::HostSessionSetup host) {
        settings.set("startup", "model", model);
        if (!startupPresets)
            for (const std::string& m : cu1600::settingsDecl().models) settings.set("preset", m, "");
        calcu::settings::HostDirs dirs;
        dirs.frontend = calcu::settings::FrontendKind::Given;
        cu1600::BundleDirs bundle{kCardsDir, "examples"};
        bundle.roms = "roms";
        bundle.hostDriveRom = "firmware/pc1600-hostdrive";
        bundle.floppies = calcu::media::sourceTreeFloppies();
        bundle.cassettes = calcu::media::sourceTreeCassettes();
        paths = std::make_unique<cu1600::AppPaths>(typed, dirs, bundle);
        cu1600::SharpAppPartOptions options;
        options.hostFolders = hostFolders;
        part = std::make_shared<cu1600::SharpAppPart>(typed, *paths, std::move(options));
        web = std::make_unique<cu1600::SharpWebPart>(*part, std::string());
        host.after = {web.get()};
        host.owned = part;
        app = calcu::shell::makeHostSession(*part, std::move(host));
    }
    ~App1403() {
        if (app.session) app.session->close();
        app = {};
    }
    App1403(const App1403&) = delete;
    App1403& operator=(const App1403&) = delete;
};

} // namespace c1403::test
