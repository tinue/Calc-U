#include <cstdlib>
#include <memory>

#include "HarnessProduct.hpp"
#include "PresetRules1403.hpp"
#include "Product1403.hpp"
#include "harness/Run.hpp"
#include "parts/LibraryParts.hpp"

// The ROM folder the product's tests use, set by CMake.
#ifndef CALCU1403_ROM_DIR
#define CALCU1403_ROM_DIR "roms"
#endif
#ifndef CALCU1403_VERSION
#define CALCU1403_VERSION "0.1"
#endif

namespace c1403 {

namespace {

using namespace calcu;

// Calc-U-1403 in the harness: the library's parts on the run's settings and
// places, typing in emulated time, the ROM set of roms/ (or of the folder
// CALCU1403_ROMS_DIR names).
class HarnessProduct1403 final : public harness::HarnessProduct {
public:
    std::string_view name() const override { return "Calc-U-1403"; }
    std::string_view shortName() const override { return "c1403"; }
    std::string_view version() const override { return CALCU1403_VERSION; }
    const settings::ProductDecl& settingsDecl() const override { return c1403::settingsDecl(); }

    roms::LookupResult prepare(harness::RunSetup& r) override {
        parts_.reset();
        const char* dir = std::getenv("CALCU1403_ROMS_DIR");
        roms::LookupResult roms = lookUpRoms(roms::DirectoryBundle(dir && *dir ? dir : CALCU1403_ROM_DIR));
        font_ = displayFont(roms.set.get());
        parts::LibraryPartsSetup s;
        s.machines = &machines_;
        s.settings = &r.settings();
        s.paths = &r.paths();
        s.roms = roms;
        s.hosting = sessions::Hosting::VirtualTime;
        s.typing = &typing_;
        s.presetRules = &rules_;
        s.debugger = debuggerSetup();
        s.productName = "Calc-U-1403";
        parts_ = std::make_unique<parts::LibraryParts>(std::move(s));
        return roms;
    }
    parts::LibraryParts& libraryParts() override { return *parts_; }
    std::vector<sessions::SessionPart*> sessionParts(const std::vector<sessions::SessionPart*>& host) override {
        return parts_->sessionParts(parts::SessionSlots{host, {}, {}, {}});
    }
    harness::DisplayText readDisplay(const machine::DisplayOutput& o, const machine::MachineDescriptor& d) override {
        const auto* f = std::get_if<machine::DotMatrixFrame>(&o.frame);
        if (!f) return {};
        harness::DisplayText t = harness::readDotMatrix(*f, font_, o.indicators, d.display.indicators);
        t.on = o.on;
        return t;
    }

private:
    Machines1403 machines_;
    Typing1403 typing_;
    harness::GlyphFont font_;
    PresetRules1403 rules_{font_};   // reads font_ as prepare() sets it
    std::unique_ptr<parts::LibraryParts> parts_;
};

} // namespace

std::unique_ptr<calcu::harness::HarnessProduct> makeHarnessProduct() { return std::make_unique<HarnessProduct1403>(); }

} // namespace c1403
