#pragma once
#include "TestDebugParts.hpp"
#include "TestMachines.hpp"
#include "TestRomFiles.hpp"
#include "harness/Commands.hpp"
#include "harness/Product.hpp"
#include "harness/Run.hpp"
#include "paper/PaperPart.hpp"
#include "parts/LibraryParts.hpp"
#include "presets/Source.hpp"
#include "sessions/SessionPart.hpp"
#include <memory>
#include <optional>
#include <string>
#include <vector>

// The product made for the harness tests: Calc-U-Test,
// short form `test`, command word `test`; the test machines' models test-seg
// and test-dot (library/machine/tests/TestMachines.hpp), test-seg offering
// the machine state and the INSPECTOR's views; a segment rule and a three-glyph font; a product topic
// `test.count`; the commands `test mapping` (echoes its parsed value), `test
// operation <ticks>` (an operation of that length), `test fail` (a notice
// that names a file in the save folder, then refused) and `test count`; the
// typing part with a profile per model (test-seg: the digits 0-3,
// `clr` as ENTER; test-dot: a-c, `on` as ENTER; a minimum hold of 10 ms,
// typed text 10 ms down and 5 ms up, no readiness wait); the
// full ROM set of the test catalogue in a temporary bundle; the preset
// rules of library/presets/tests/TestPresetRules.hpp and
// bundled presets (`examples:startup/seg.test-seg`, `examples:basic/two.test-seg`);
// the test printers TD-20 and TP-4 (the paper test
// catalogue) with a PaperPart, and the settings keys [preset] per model;
// the test processor in both models' machines
// (TestCpu.hpp, the program of TestDebugParts.hpp) and a DebuggerPart with
// the test rules, trace format and symbol table of TestDebugParts.hpp;
// the program loader a test gives (programLoader). Used by the library tests and by `calcu_test`, never product code.

namespace calcu::presets::test {
class TestPresetRules;
}
namespace calcu::debugger {
class DebuggerPart;
}

namespace calcu::harness::test {

// The three glyphs of the test font (cells of 6 × 8): "A", "B" and "C".
GlyphFont testFont();

class TestProduct final : public HarnessProduct {
public:
    TestProduct();
    ~TestProduct() override;

    std::string_view name() const override { return "Calc-U-Test"; }
    std::string_view shortName() const override { return "test"; }
    std::vector<Alias> aliases() const override { return aliases_; }
    std::string_view version() const override { return version_; }
    // The test catalogue with the test printers TD-20 and TP-4.
    const machine::Catalogue& catalogue() const { return machine::test::paperTestCatalogue(); }
    const settings::ProductDecl& settingsDecl() const override;
    // The lookup over the test bundle, as prepare() makes it.
    roms::LookupResult lookUpRoms() const;
    startup::ProductMachines& machines() { return machines_; }
    DisplayText readDisplay(const machine::DisplayOutput&, const machine::MachineDescriptor&) override;
    void addCommands(CommandRegistry&) override;
    std::vector<sessions::SessionPart*> sessionParts(const std::vector<sessions::SessionPart*>& host) override;
    parts::LibraryParts& libraryParts() override { return *parts_; }
    // The run's parts (after prepare()), for the tests.
    presets::ProductRules* presetRules();
    typing::TypingPart* typingPart() { return &parts_->typing(); }
    paper::PaperPart* paperPart() { return &parts_->paper(); }
    debugger::DebuggerPart* debuggerPart() { return &parts_->debugger(); }
    // With `media`, the kinds of library/media/tests/TestKinds.hpp
    // (a bundled disk template `Formatted`) and machines that offer their
    // media places; off by default, so that the other tests' lists stay.
    bool media = false;
    // The program loader of the program tests (opening/tests); none by
    // default, so the product has no program kinds.
    opening::ProgramLoader* programLoader = nullptr;
    // With it, one model's own loader; the others keep `programLoader`.
    std::pair<machine::ModelId, opening::ProgramLoader*> otherLoader{};
    // The product's ROM policy; RomPolicy::PerModel for the tests of a
    // start with some files missing.
    roms::RomPolicy policy = roms::RomPolicy::AllOrNothing;
    // The models the host draws (LibraryPartsSetup::hostDraws); null: every model.
    startup::MachineControl::HostDraws hostDraws;

    // For the tests: the bundle folder (a file can be removed), the
    // model to start with under the default settings (the fallback model of
    // the declaration; test-seg unless set), the version.
    const roms::test::TempFolder& romFolder() const { return roms_; }
    const roms::test::TempFolder& presetFolder() const { return presetFolder_; }   // the bundle (`examples:`)
    std::optional<machine::ModelId> startModel;
    std::vector<Alias> aliases_;   // none by default
    std::string version_ = "1.0-test";
    // Every press of the test profiles waits for key readiness (with
    // a machine that is never ready, the `key` command gives up after an hour).
    void pressesWaitForReadiness();
    // The members the run asked, in order ("prepare <save
    // folder>", "sessionParts").
    roms::LookupResult prepare(RunSetup&) override;
    mutable std::vector<std::string> asked;
    // The test processor's program and options of the next machines.
    machine::test::TestProgram& nextCpu() { return builder_.cpu; }

private:
    struct Builder final : machine::MachineBuilder {
        machine::test::TestBuilder inner;
        machine::test::TestProgram cpu = debugger::test::defaultProgram();
        machine::BuildResult build(const machine::BuildRequest&, const machine::Catalogue&) override;
    };
    struct Part;
    struct Typing;
    struct Debug;
    // The ProductMachines over the test machines: the bare model, no
    // sound on test-seg, 8000 samples a second on test-dot, a bound of 1 s.
    struct Machines final : startup::ProductMachines {
        explicit Machines(TestProduct& p) : product(p) {}
        TestProduct& product;
        const machine::Catalogue& catalogue() const override { return product.catalogue(); }
        machine::MachineBuilder& builder() override { return product.builder_; }
        startup::MachinePlan builtInDefault(const machine::ModelId& m) override { return startup::MachinePlan{m, {}, {}, nullptr}; }
        pacing::PacingProfile pacingProfile(const machine::ModelId&) const override { return {}; }
        int soundRate(const machine::ModelId&) const override { return 8000; }
        machine::Seconds readinessBound(const machine::ModelId&) const override { return machine::Seconds(1.0); }
    };
    mutable settings::ProductDecl decl_;
    roms::test::TempFolder roms_;
    roms::test::TestTextReader reader_;
    Builder builder_;
    Machines machines_{*this};
    std::vector<media::KindDecl> mediaKinds();
    roms::LookupResult lookUp() const;
    std::unique_ptr<Part> part_;
    std::unique_ptr<Typing> typing_;
    std::unique_ptr<Debug> debug_;
    std::unique_ptr<presets::test::TestPresetRules> presetRules_;
    roms::test::TempFolder presetFolder_{"calcu-test-presets"};
    roms::test::TempFolder mediaFolder_{"calcu-test-media"};   // the bundled media
    std::unique_ptr<presets::DirectoryPresetBundle> bundle_;
    // The parts outside a run (a frontend's, the attach tests) on the
    // defaults and no folders; prepare() replaces them with the run's.
    std::unique_ptr<settings::SettingsFile> ownSettings_;
    std::unique_ptr<settings::Paths> ownPaths_;
    std::unique_ptr<parts::LibraryParts> parts_;
    // The library's parts on the settings and places of a
    // run (or the own ones), typing in emulated time, the product's data.
    parts::LibraryPartsSetup partsSetup(settings::SettingsFile&, const settings::Paths&);
};

// The test product as the CLI's factory gives it.
std::unique_ptr<HarnessProduct> makeTestProduct();

// One run of the test product: its server, started with `options`.
struct TestRun {
    TestProduct product;
    std::unique_ptr<Server> server;
    std::string error;
    explicit TestRun(RunOptions options = {}, std::optional<machine::ModelId> model = std::nullopt, bool media = false) {
        product.startModel = std::move(model);
        product.media = media;
        server = Server::start(product, options, &error);
    }
    // The reply to one line, as written.
    std::string line(const std::string& l) { return server->line(l).text; }
    machine::test::TestMachine& machine() {
        return static_cast<machine::test::TestMachine&>(*server->host().session().context().machine());
    }
};

} // namespace calcu::harness::test
