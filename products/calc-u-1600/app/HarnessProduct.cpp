#include "app/HarnessProduct.hpp"

#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Machine/Models1403.hpp"
#include "Product1403.hpp"
#include "app/AppPaths.hpp"
#include "app/LcdTextPart.hpp"
#include "app/SerialScripts.hpp"
#include "app/Settings.hpp"
#include "app/SharpAppPart.hpp"
#include "app/SharpHarnessCommands.hpp"
#include "app/SharpTopics.hpp"
#include "dap/DapPart.hpp"
#include "harness/DapServeAddOn.hpp"
#include "harness/Run.hpp"
#include "harness/ServeAddOn.hpp"
#include "media/SourceTreeMedia.hpp"
#include "roms/Bundle.hpp"
#include "sessions/AppSession.hpp"

// The product folder, set by CMake.
#ifndef CALCU1600_DIR
#define CALCU1600_DIR "."
#endif
// The bundled devices of this build, set by CMake.
#ifndef CALCU1600_DEVICES_DIR
#define CALCU1600_DEVICES_DIR ""
#endif

namespace cu1600 {

namespace {

using namespace calcu;

const std::string kDir = CALCU1600_DIR;
const std::string kModules = kDir + "/frontends/qt6/resources/cards";

class SharpHarnessProduct final : public harness::HarnessProduct {
public:
    ~SharpHarnessProduct() override { endRun(); }

    std::string_view name() const override { return "Calc-U-1600"; }
    std::string_view shortName() const override { return "c1600"; }
    std::vector<Alias> aliases() const override { return {{"c1403", machine::ModelId{c1403::kPc1403H}}}; }
    bool takesDevices() const override { return true; }
    std::string_view version() const override { return CALCU1600_VERSION; }   // APP_VERSION of the Qt build (CMake)
    const settings::ProductDecl& settingsDecl() const override { return cu1600::settingsDecl(); }

    // The app layer of this run, on its settings and folders (the save and
    // output folders as the run passes them, the run's own home); its one ROM
    // lookup is the run's.
    roms::LookupResult prepare(harness::RunSetup& r) override {
        endRun();
        settings_ = std::make_unique<Settings>(r.settings());
        // The bundled files where the source tree has them, or all in the
        // app's data folder as the Qt app carries them (one folder, as
        // frontends/qt6/app/AppPaths gives it).
        BundleDirs bundle;
        if (!r.options().appData.empty()) {
            bundle.bundledResources = r.options().appData;
        } else {
            bundle.bundledResources = kModules;
            bundle.bundledExamples = kDir + "/examples";
            bundle.roms = kDir + "/roms";
            bundle.modules = kModules;
            bundle.hostDriveRom = kDir + "/firmware/pc1600-hostdrive";
            bundle.devices = CALCU1600_DEVICES_DIR;
            bundle.floppies = calcu::media::sourceTreeFloppies();
            bundle.cassettes = calcu::media::sourceTreeCassettes();
        }
        bundle.moreDevices = r.options().devices;
        if (const char* roms = std::getenv("CALCU1600_ROMS_DIR"); roms && *roms) bundle.roms = roms;
        paths_ = std::make_unique<AppPaths>(*settings_, r.hostDirs(), bundle);
        SharpAppPartOptions o;
        o.hostFolders = true;
        o.hosting = sessions::Hosting::VirtualTime;
        o.serialLinksOnRequest = true;
        o.models = Models::All;
        part_ = std::make_unique<SharpAppPart>(*settings_, *paths_, std::move(o));
        SharpAppPart* part = part_.get();
        serial_ = std::make_unique<SerialScriptsPart>([part](const std::string& port) {
            return part->serialLinked(serialLinkFile(port));
        });
        return part_->romLookup();
    }

    calcu::parts::LibraryParts& libraryParts() override { return part_->libraryParts(); }

    // The app layer's parts (the library's among them), then the display
    // text and the serial ports' scripts.
    std::vector<sessions::SessionPart*> sessionParts(const std::vector<sessions::SessionPart*>& host) override {
        return part_->sessionParts(host, {&lcd_, serial_.get()});
    }

    harness::DisplayText readDisplay(const machine::DisplayOutput& o, const machine::MachineDescriptor& d) override {
        if (isSc61860(d.model)) return c1403::readDisplay(o, part_->displayFont(), d).value_or(harness::DisplayText{});
        return lcd_.read(o, d);
    }

    std::vector<harness::ServeAddOn*> serveAddOns() override { return {&dapAddOn_}; }

    // The product's commands under its word.
    void addCommands(harness::CommandRegistry& r) override {
        SharpHarnessParts parts;
        parts.app = [this] { return part_.get(); };
        parts.serial = [this] { return serial_.get(); };
        addSharpHarnessCommands(r, std::move(parts));
    }

private:
    void endRun() {
        serial_.reset();
        part_.reset();
        paths_.reset();
        settings_.reset();
    }

    // The run's app layer (prepare).
    std::unique_ptr<Settings> settings_;
    std::unique_ptr<AppPaths> paths_;
    std::unique_ptr<SharpAppPart> part_;
    std::unique_ptr<SerialScriptsPart> serial_;
    LcdTextPart lcd_;
    harness::DapServeAddOn dapAddOn_{[this]() -> dap::DapPart* { return part_ ? part_->dapPart() : nullptr; }};
};

} // namespace

std::unique_ptr<calcu::harness::HarnessProduct> makeHarnessProduct() { return std::make_unique<SharpHarnessProduct>(); }

} // namespace cu1600
