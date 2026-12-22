// The start and the switches with a ROM set by RomPolicy::PerModel that lacks
// files, or in a host that does not draw every model: what can run starts,
// what cannot is refused naming its files or the missing faceplate.
#include "Files.hpp"
#include "TestHarness.hpp"
#include "TestPresetLoader.hpp"
#include "TestProductMachines.hpp"

using namespace calcu::startup;
using namespace calcu::startup::test;
using calcu::applog::AppLogLevel;

namespace {
bool anyHas(const std::vector<std::string>& lines, const std::string& part) {
    for (const auto& l : lines)
        if (l.find(part) != std::string::npos) return true;
    return false;
}
} // namespace

TEST(partial_set_starts_the_first_model_that_runs) {
    RigOptions o;
    o.settings = "[startup]\nmodel = test-seg\nlast-model = test-seg\n";
    o.roms = partialRoms({"test-seg.rom"});
    Rig r(o);
    CHECK(r.done(r.startCall));
    CHECK(r.machine() && r.machine()->model() == mt::kDot);   // the first in catalogue order that runs
    const auto notices = r.notices();
    CHECK(anyHas(notices, "The test-seg cannot run: test-seg.rom is missing. The test-dot starts."));
    CHECK(r.appLog.has(AppLogLevel::Warn, "test-seg.rom"));
    CHECK(r.appLog.has(AppLogLevel::Warn, "keep the test-seg from running"));
    // The setting stays as it was.
    CHECK(calcu::testing::readText(r.iniPath).find("model = test-seg\n") != std::string::npos);
    // The frontends get the text while nothing has started.
    const auto* missing = r.fe.state<RomsMissingState>(kRomsMissingTopic);
    CHECK(missing && missing->text.find("Some ROM files are missing or bad; the test-dot can run.\n\n"
                                        "The test-seg needs:\n  test-seg.rom  missing\n") == 0);
}

TEST(partial_set_with_the_startup_model_running_says_what_cannot) {
    RigOptions o;
    o.settings = "[startup]\nmodel = test-seg\n";
    o.roms = partialRoms({"test-dot-v1.rom"});   // test-dot runs in V2 only
    Rig r(o);
    CHECK(r.done(r.startCall));
    CHECK(r.machine() && r.machine()->model() == mt::kSeg);
    CHECK(anyHas(r.notices(), "test-dot-v1.rom is missing or bad; every model can run."));
    CHECK(r.appLog.has(AppLogLevel::Warn, "test-dot-v1.rom"));
}

TEST(start_naming_a_model_that_cannot_run_takes_the_startup_model) {
    RigOptions o;
    o.settings = "";
    o.start = false;
    o.roms = partialRoms({"test-seg.rom"});
    Rig r(o);
    const CallId c = r.send("start", Value::object({{"model", "test-seg"}}));
    r.callWhileBusy();
    CHECK(r.done(c));
    CHECK(r.machine() && r.machine()->model() == mt::kDot);
    CHECK(anyHas(r.notices(), "The test-seg cannot run: test-seg.rom is missing. The test-dot starts."));
    CHECK(r.appLog.has(AppLogLevel::Warn, "The start names the test-seg, which cannot run"));
}

TEST(model_switch_to_a_model_that_cannot_run_refused_before_a_build) {
    RigOptions o;
    o.roms = partialRoms({"test-seg.rom"});
    Rig r(o);
    CHECK(r.machine() && r.machine()->model() == mt::kDot);
    const int builds = r.product.builds();
    const CallId c = r.send("model", Value::object({{"name", "test-seg"}}));
    r.callWhileBusy();
    CHECK(!r.done(c));
    CHECK_EQ(r.reason(c), std::string("The test-seg cannot run: test-seg.rom is missing."));
    CHECK_EQ(r.product.builds(), builds);
    CHECK(r.machine() && r.machine()->model() == mt::kDot);
}

TEST(variant_switch_to_a_variant_that_cannot_run_refused) {
    RigOptions o;
    o.settings = "[startup]\nmodel = test-dot\n";
    o.roms = partialRoms({"test-dot-font.txt", "test-dot-v2.rom"});
    Rig r(o);
    CHECK(r.machine() && r.machine()->model() == mt::kDot);
    const int builds = r.product.builds();
    const CallId c = r.send("variant", Value::object({{"name", "V2"}}));
    r.callWhileBusy();
    CHECK(!r.done(c));
    CHECK_EQ(r.reason(c),
             std::string("The test-dot (variant V2) cannot run: test-dot-v2.rom and test-dot-font.txt are missing."));
    CHECK_EQ(r.product.builds(), builds);
}

TEST(nothing_runs_start_refused_naming_the_files) {
    RigOptions o;
    o.roms = partialRoms({"test-seg.rom", "test-dot-v1.rom", "test-dot-v2.rom"});
    Rig r(o);
    CHECK(!r.done(r.startCall));
    CHECK(r.reason(r.startCall).find("Test-Product cannot start: no model has all its ROM files.\n") == 0);
    CHECK(r.reason(r.startCall).find("The test-seg needs:\n  test-seg.rom  missing\n") != std::string::npos);
    CHECK(r.machine() == nullptr);
    CHECK_EQ(r.product.builds(), 0);
    CHECK(r.appLog.has(AppLogLevel::Error, "Test-Product cannot start"));
}

TEST(fallback_start_keeps_last_model_a_later_machine_writes_it) {
    RigOptions o;
    o.settings = "[startup]\nmodel = last\nlast-model = test-seg\n";
    o.roms = partialRoms({"test-seg.rom"});
    Rig r(o);
    CHECK(r.done(r.startCall));
    CHECK(r.machine() && r.machine()->model() == mt::kDot);
    // The start stands in for the test-seg: last-model keeps it for when its file is there.
    CHECK_EQ(r.settings->text("startup", "last-model"), std::string("test-seg"));
    CHECK(calcu::testing::readText(r.iniPath).find("last-model = test-seg\n") != std::string::npos);
    // A machine the user picks afterwards is recorded as usual (the test
    // catalogue has no third model, so a variant switch builds it).
    const CallId c = r.send("variant", Value::object({{"name", "V2"}}));
    r.callWhileBusy();
    CHECK(r.done(c));
    CHECK_EQ(r.settings->text("startup", "last-model"), std::string("test-dot"));
    CHECK(calcu::testing::readText(r.iniPath).find("last-model = test-dot\n") != std::string::npos);
}

TEST(start_with_some_files_missing_and_its_model_running_writes_last_model) {
    RigOptions o;
    o.settings = "[startup]\nmodel = last\nlast-model = test-seg\n";
    o.start = false;
    o.roms = partialRoms({"test-dot-font.txt"});   // both models run
    Rig r(o);
    const CallId c = r.send("start", Value::object({{"model", "test-dot"}}));
    r.callWhileBusy();
    CHECK(r.done(c));
    CHECK_EQ(r.settings->text("startup", "last-model"), std::string("test-dot"));
}

TEST(startup_preset_naming_a_variant_that_cannot_run_cannot_load) {
    TestPresetLoader loader;
    TestPresetLoader::Preset p;
    p.plan = MachinePlan{mt::kDot, VariantId{"V2"}, {}, nullptr};
    loader.presets["dot.preset.yaml"] = p;
    RigOptions o;
    o.settings = "[startup]\nmodel = test-dot\n[preset]\ntest-dot = dot.preset.yaml\n";
    o.loader = &loader;
    o.roms = partialRoms({"test-dot-font.txt"});
    Rig r(o);
    CHECK(r.done(r.startCall));
    CHECK(anyHas(r.notices(), "could not be loaded: The test-dot (variant V2) cannot run: test-dot-font.txt is missing."));
    CHECK(r.machine() && r.machine()->model() == mt::kDot && r.machine()->variant() == VariantId{"V1"});
    CHECK(r.startup->control().lastBuild() && r.startup->control().lastBuild()->origin == BuildOrigin::Start);
}

// A variant set in [rom] without its files: the default one, and a notice,
// but not where the startup preset names its own.
TEST(rom_setting_that_cannot_run_takes_the_default_with_a_notice) {
    TestPresetLoader loader;
    loader.presets["none"].plan = MachinePlan{mt::kDot, std::nullopt, {}, nullptr};
    loader.presets["own"].plan = MachinePlan{mt::kDot, VariantId{"V1"}, {}, nullptr};
    const std::string said = "test-dot-v2.rom is missing. It starts in its default variant, V1.";
    for (const char* preset : {"", "none", "own"}) {
        RigOptions o;
        o.settings = std::string("[startup]\nmodel = test-dot\n[rom]\ntest-dot = V2\n[preset]\ntest-dot = ") + preset + "\n";
        o.loader = &loader;
        o.roms = partialRoms({"test-dot-v2.rom"});
        Rig r(o);
        CHECK(r.done(r.startCall));
        CHECK(r.machine() && r.machine()->variant() == VariantId{"V1"});
        CHECK_EQ(anyHas(r.notices(), said), std::string(preset) != "own");
        CHECK_EQ(r.appLog.has(AppLogLevel::Warn, said), std::string(preset) != "own");
    }
}

// ── What the host draws ─────────────────────────────────────────────────

TEST(host_without_the_startup_models_faceplate_starts_the_first_it_draws) {
    RigOptions o;
    o.settings = "[startup]\nmodel = test-seg\nlast-model = test-seg\n";
    o.hostDraws = [](const ModelId& m) { return m != mt::kSeg; };
    Rig r(o);
    CHECK(r.done(r.startCall));
    CHECK(r.machine() && r.machine()->model() == mt::kDot);
    CHECK(anyHas(r.notices(), "The test-seg has no faceplate here. The test-dot starts."));
    CHECK(!r.appLog.has(AppLogLevel::Warn, "ROM files"));
    // The settings stay as they were.
    const std::string ini = calcu::testing::readText(r.iniPath);
    CHECK(ini.find("model = test-seg\n") != std::string::npos);
    CHECK(ini.find("last-model = test-seg\n") != std::string::npos);
}

TEST(start_naming_a_model_the_host_does_not_draw_takes_the_startup_model) {
    RigOptions o;
    o.settings = "[startup]\nmodel = test-dot\n";
    o.start = false;
    o.hostDraws = [](const ModelId& m) { return m != mt::kSeg; };
    Rig r(o);
    const CallId c = r.send("start", Value::object({{"model", "test-seg"}}));
    r.callWhileBusy();
    CHECK(r.done(c));
    CHECK(r.machine() && r.machine()->model() == mt::kDot);
    CHECK(anyHas(r.notices(), "The test-seg has no faceplate here. The test-dot starts."));
    CHECK(r.appLog.has(AppLogLevel::Warn, "which cannot run (The test-seg has no faceplate here.)"));
}

TEST(model_switch_to_a_model_the_host_does_not_draw_refused) {
    RigOptions o;
    o.settings = "[startup]\nmodel = test-dot\n";
    o.hostDraws = [](const ModelId& m) { return m != mt::kSeg; };
    o.roms = partialRoms({"test-dot-v2.rom"});   // a ROM reason keeps its sentence
    Rig r(o);
    CHECK(r.machine() && r.machine()->model() == mt::kDot);
    const int builds = r.product.builds();
    const CallId c = r.send("model", Value::object({{"name", "test-seg"}}));
    r.callWhileBusy();
    CHECK(!r.done(c));
    CHECK_EQ(r.reason(c), std::string("The test-seg has no faceplate here."));
    CHECK_EQ(r.product.builds(), builds);
    const CallId v = r.send("variant", Value::object({{"name", "V2"}}));
    r.callWhileBusy();
    CHECK_EQ(r.reason(v), std::string("The test-dot (variant V2) cannot run: test-dot-v2.rom is missing."));
    CHECK((r.startup->control().runnableModels() == std::vector<ModelId>{mt::kDot}));
}

// ── The notices: why a model cannot run, then which starts ─────────────

TEST(partial_set_with_the_startup_model_running_says_why_another_cannot) {
    RigOptions o;
    o.settings = "[startup]\nmodel = test-dot\n";
    o.roms = partialRoms({"test-seg.rom"});
    Rig r(o);
    CHECK(r.done(r.startCall));
    CHECK(r.machine() && r.machine()->model() == mt::kDot);
    CHECK(anyHas(r.notices(), "The test-seg cannot run: test-seg.rom is missing. The test-dot starts."));
}

TEST(a_file_that_is_there_but_bad_is_missing_or_bad) {
    RigOptions o;
    o.settings = "[startup]\nmodel = test-dot\n";
    auto roms = partialRoms({"test-seg.rom"});
    roms.missing.files.front().problem = calcu::roms::Problem::WrongAmount;
    o.roms = roms;
    Rig r(o);
    CHECK(anyHas(r.notices(), "The test-seg cannot run: test-seg.rom is missing or bad. The test-dot starts."));
}

TEST(roms_missing_text_names_only_the_models_the_host_draws) {
    RigOptions o;
    o.hostDraws = [](const ModelId& m) { return m != mt::kSeg; };
    o.roms = partialRoms({"test-seg.rom", "test-dot-v1.rom", "test-dot-v2.rom"});
    Rig r(o);
    CHECK(!r.done(r.startCall));
    const auto* missing = r.fe.state<RomsMissingState>(kRomsMissingTopic);
    CHECK(missing && missing->text.find("Test-Product cannot start: no model has all its ROM files.\n") == 0);
    CHECK(missing && missing->text.find("test-seg") == std::string::npos);
    CHECK(missing &&
          missing->text.find("The test-dot (variant V1) needs:\n  test-dot-v1.rom  missing\n") != std::string::npos);
    CHECK_EQ(r.reason(r.startCall), missing ? missing->text : std::string());
}
