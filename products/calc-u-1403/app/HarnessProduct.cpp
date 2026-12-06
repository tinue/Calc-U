#include <cstdlib>
#include <fstream>
#include <memory>

#include "HarnessProduct.hpp"
#include "PresetRules1403.hpp"
#include "Product1403.hpp"
#include "Loader1403.hpp"
#include "Program/ProgramFile.hpp"
#include "files/Files.hpp"
#include "harness/Commands.hpp"
#include "harness/DapServeAddOn.hpp"
#include "harness/HarnessHost.hpp"
#include "harness/Run.hpp"
#include "media/SourceTreeMedia.hpp"
#include "opening/Classify.hpp"
#include "parts/LibraryParts.hpp"
#include "presets/Source.hpp"
#include "sessions/AppSession.hpp"
#include "sessions/LibraryTopics.hpp"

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
using harness::CommandContext;
using harness::doneReply;
using harness::refusedReply;
using harness::Reply;

machine::Machine* machineOf(CommandContext& c) { return c.host.session().context().machine(); }

// The BASIC program as listing lines (the de-tokenizer's).
Reply listBasicCmd(CommandContext& c) {
    if (!c.line.argText.empty()) return refusedReply("usage: c1403 list-basic");
    machine::Machine* m = machineOf(c);
    if (!m) return refusedReply(sessions::kNoMachine);
    std::string why;
    auto lines = listProgram(*m, &why);
    if (!lines) return refusedReply(why);
    harness::Value arr = harness::Value::array();
    for (const std::string& line : *lines) arr.push(line);
    return doneReply(std::move(arr), std::move(*lines));
}

// The BASIC program into a file: a CSAVE tape image (ID 70) for .tap, else a
// listing.
Reply saveBasicCmd(CommandContext& c) {
    const std::vector<std::string> w = harness::words(c.line.argText);
    if (w.size() != 1) return refusedReply("usage: c1403 save-basic <file.bas|file.tap>");
    machine::Machine* m = machineOf(c);
    if (!m) return refusedReply(sessions::kNoMachine);
    std::string why;
    auto lines = listProgram(*m, &why);
    if (!lines) return refusedReply(why);
    std::string text;
    for (const std::string& line : *lines) text += line + "\n";
    std::vector<std::uint8_t> bytes(text.begin(), text.end());
    if (opening::lowerAscii(w[0]).ends_with(".tap")) {
        std::string name = files::toPath(w[0]).stem().string();
        if (name.size() > 7) name.resize(7);
        bytes = program::tapeImage(text, name, &why, machine::first<ProgramMemory>(*m)->basic());
        if (bytes.empty()) return refusedReply(why);
    }
    std::ofstream out(files::toPath(w[0]), std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!out) return refusedReply("The file " + w[0] + " cannot be written.");
    return doneReply();
}

// Calc-U-1403 in the harness: every model, the PC-1421 too; the library's
// parts on the run's settings and places, typing in emulated time, the ROM
// set of roms/ (or of the folder CALCU1403_ROMS_DIR names), the bundled
// examples and media where the source tree has them, or all of them in the
// app's data folder (RunOptions::appData); `serve --dap` (the DAP server).
class HarnessProduct1403 final : public harness::HarnessProduct {
public:
    std::string_view name() const override { return kProductName; }
    std::string_view shortName() const override { return "c1403"; }
    std::string_view version() const override { return CALCU1403_VERSION; }
    const settings::ProductDecl& settingsDecl() const override { return c1403::settingsDecl(); }

    roms::LookupResult prepare(harness::RunSetup& r) override {
        parts_.reset();
        // The source tree's folders, or the app's data folder as the Qt app
        // carries them (frontends/qt6/app/AppPaths): the ROMs at its top,
        // examples/, floppies/ and cassettes/ below it.
        const std::string& appData = r.options().appData;
        const char* dir = std::getenv("CALCU1403_ROMS_DIR");
        const std::string romDir = dir && *dir ? dir : appData.empty() ? CALCU1403_ROM_DIR : appData;
        roms::LookupResult roms = lookUpRoms(roms::DirectoryBundle(romDir), harnessCatalogue());
        data_.font = displayFont(roms.set.get());
        parts::LibraryPartsSetup s = librarySetup(data_, r.settings(), r.paths(), roms, /*hostFolders=*/true,
                                                  appData.empty() ? calcu::media::sourceTreeMedia() : appData);
        s.hosting = sessions::Hosting::VirtualTime;
        examples_ = std::make_unique<presets::DirectoryPresetBundle>(
            files::toPath(appData.empty() ? std::string(CALCU1403_EXAMPLES_DIR) : appData + "/examples"));
        s.bundle = examples_.get();
        parts_ = std::make_unique<parts::LibraryParts>(std::move(s));
        return roms;
    }
    parts::LibraryParts& libraryParts() override { return *parts_; }
    void addCommands(harness::CommandRegistry& r) override {
        r.addProduct("c1403", "list-basic", listBasicCmd, "list-basic  the BASIC program as listing lines");
        r.addProduct("c1403", "save-basic", saveBasicCmd,
                     "save-basic <file>  the BASIC program into a listing, or a tape image (.tap)");
    }
    std::vector<sessions::SessionPart*> sessionParts(const std::vector<sessions::SessionPart*>& host) override {
        return parts_->sessionParts(parts::SessionSlots{host, {}, {&data_.driveLog}, {}});
    }
    harness::DisplayText readDisplay(const machine::DisplayOutput& o, const machine::MachineDescriptor& d) override {
        return c1403::readDisplay(o, data_.font, d).value_or(harness::DisplayText{});
    }
    // `serve --dap <port>`: the DAP server of the run's session.
    std::vector<harness::ServeAddOn*> serveAddOns() override { return {&dapAddOn_}; }

private:
    ProductData1403 data_{harnessCatalogue()};   // its preset rules read the font as prepare() sets it
    std::unique_ptr<presets::DirectoryPresetBundle> examples_;   // before parts_: it outlives them
    std::unique_ptr<parts::LibraryParts> parts_;
    harness::DapServeAddOn dapAddOn_{[this]() -> dap::DapPart* { return parts_ ? parts_->dap() : nullptr; }};
};

} // namespace

std::unique_ptr<calcu::harness::HarnessProduct> makeHarnessProduct() { return std::make_unique<HarnessProduct1403>(); }

} // namespace c1403
