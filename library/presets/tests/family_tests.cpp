// The header key `family:`: a preset for every model with one firmware. The
// two test models are one family here.
#include "PresetRig.hpp"
#include "TestHarness.hpp"

using namespace calcu::presets;
using namespace calcu::presets::test;
namespace machine = calcu::machine;

namespace {

const machine::Catalogue& oneFamily() {
    static const machine::Catalogue cat = [] {
        std::vector<machine::MachineDescriptor> models = mt::testCatalogue().models();
        for (auto& m : models) m.group = machine::ModelGroupId{"test"};
        return machine::Catalogue(models, mt::testCatalogue().peripherals());
    }();
    return cat;
}

std::string familyHeader(const std::string& model = "test-seg") { return "format-version: 2\nfamily: " + model + "\n"; }

struct FamilyReading : Reading {
    std::variant<LoadPlan, ReadError> readFor(const std::string& text, const machine::ModelId* m,
                                              const machine::Catalogue& cat = oneFamily()) {
        const auto src = contentSource(text, "t.test-seg", home);
        return readPreset(*src, ReadSetup{vocabulary, rules, cat, &typingProduct}, m);
    }
    std::string errorFor(const std::string& text, const machine::ModelId* m, const machine::Catalogue& cat = oneFamily()) {
        const auto r = readFor(text, m, cat);
        const auto* e = std::get_if<ReadError>(&r);
        return e ? e->message : std::string();
    }
};

RigOptions family(const std::string& settings = {}) {
    RigOptions o;
    o.readCatalogue = &oneFamily();
    if (!settings.empty()) o.settings = settings;
    return o;
}

} // namespace

TEST(family_is_read_for_the_model_asked) {
    FamilyReading rd;
    for (const auto& m : {mt::kSeg, mt::kDot})
        for (const char* named : {"test-seg", "TEST-DOT"}) {   // any member means the family
            const auto r = rd.readFor(familyHeader(named), &m);
            const auto* p = std::get_if<LoadPlan>(&r);
            CHECK(p && p->model == m && p->byFamily && !p->variant && p->modelLine == 2);
        }
    const auto r = rd.readFor(familyHeader("test-dot"), nullptr);   // no machine: the one named
    CHECK(std::get_if<LoadPlan>(&r) && std::get<LoadPlan>(r).model == mt::kDot);
    // The rest of the file is checked against that model.
    CHECK(rd.errorFor(familyHeader() + "card-1: test-module\n", &mt::kDot).empty());
    CHECK_EQ(rd.errorFor(familyHeader() + "card-1: test-module\n", &mt::kSeg),
             std::string("t.test-seg, line 3: card-1 is not available on the test-seg."));
}

TEST(family_of_other_models_refused) {
    FamilyReading rd;
    CHECK_EQ(rd.errorFor(familyHeader(), &mt::kDot, mt::testCatalogue()),
             std::string("t.test-seg, line 2: The preset is for the test-seg, not for the test-dot."));
    CHECK(rd.errorFor(familyHeader("TI-1"), &mt::kDot).find("line 2: family: names a model of the family, without a variant") != std::string::npos);
    CHECK(!rd.errorFor(familyHeader("test-dot:V1"), &mt::kDot).empty());
    CHECK(rd.errorFor("format-version: 2\n", &mt::kDot).find("model: or family: is required") != std::string::npos);
    CHECK(!rd.errorFor(familyHeader() + "family: test-seg\n", &mt::kSeg).empty());   // twice
}

TEST(family_with_model_is_as_model) {
    FamilyReading rd;
    for (const char* text : {"format-version: 2\nfamily: test-seg\nmodel: test-dot\n", "format-version: 2\nmodel: test-dot\nfamily: test-seg\n"}) {
        const auto r = rd.readFor(text, &mt::kSeg);
        const auto* p = std::get_if<LoadPlan>(&r);
        CHECK(p && p->model == mt::kDot && !p->byFamily);
        // Not of one family: an error at the later line.
        CHECK_EQ(rd.errorFor(text, &mt::kSeg, mt::testCatalogue()),
                 std::string("t.test-seg, line 3: model: and family: do not match: the test-dot is not of the family of the test-seg."));
    }
}

TEST(family_header_names_every_model) {
    FamilyReading rd;
    auto models = [&](const std::string& text) {
        const auto h = readHeader(*contentSource(text, "t", rd.home), rd.rules, oneFamily());
        return std::get_if<PresetHeader>(&h) ? std::get<PresetHeader>(h).models : std::vector<machine::ModelId>{};
    };
    CHECK_EQ(models(familyHeader()).size(), std::size_t(2));
    CHECK(models(familyHeader() + "model: test-dot\n") == std::vector{mt::kDot});
    CHECK(models("format-version: 2\nmodel: test-dot\nfamily: test-seg\n") == std::vector{mt::kDot});
}

// Loaded by hand it builds the running model again, in the running variant.
TEST(family_loaded_keeps_model_and_variant) {
    Rig r(family());
    r.load("format-version: 2\nmodel: test-dot:V2\n");
    r.callWhileBusy();
    CHECK(r.machine() && r.machine()->model() == mt::kDot);
    const auto variant = r.machine()->variant();
    CHECK(variant && variant->value == "V2");
    const auto* before = r.machine();
    const CallId c = r.load(familyHeader());
    r.callWhileBusy();
    CHECK(r.done(c) && r.machine() != before);
    CHECK(r.machine()->model() == mt::kDot && r.machine()->variant() == variant);
    // `model:` without a variant builds the default one.
    r.load("format-version: 2\nmodel: test-dot\n");
    r.callWhileBusy();
    CHECK(r.machine()->variant() != variant);
}

// Whether a file is good does not depend on the model that runs.
TEST(family_preset_checked_while_another_family_runs) {
    Rig r;   // the test-seg runs, a family of its own
    CHECK(r.machine() && r.machine()->model() == mt::kSeg);
    const auto check = [&](const std::string& text) {
        return r.ask("check-preset", Value::object({{"content", text}}));
    };
    CHECK(check(familyHeader("test-dot")).done);
    CHECK(!check(familyHeader("test-dot") + "no-such-key: 1\n").done);
    CHECK(!r.done(r.load(familyHeader("test-dot"))));   // loading it is refused
}

// As the startup preset it builds the model that is started.
TEST(family_startup_preset_starts_either_model) {
    calcu::testing::TempFolder t("calcu-family");
    t.write("f.test-seg", familyHeader());
    const std::string ref = t / "f.test-seg";
    Rig r(family("[preset]\ntest-seg = " + ref + "\ntest-dot = " + ref + "\n"));
    CHECK(r.done(r.startCall) && r.machine() && r.machine()->model() == mt::kSeg);
    const CallId c = r.send("model", Value::object({{"name", "test-dot"}}));
    r.callWhileBusy();
    CHECK(r.done(c) && r.machine()->model() == mt::kDot);
    CHECK(r.notices().empty());
    CHECK(r.startupPart->control().lastBuild()->origin == calcu::startup::BuildOrigin::StartupPreset);
}
