// The start, with the stand-in for the presets' loader.
#include "Files.hpp"
#include "TestHarness.hpp"
#include "TestPresetLoader.hpp"
#include "TestProductMachines.hpp"

using namespace calcu::startup;
using namespace calcu::startup::test;
using calcu::sessions::Hosting;

namespace {
bool holds(TestMachine& m, const char* place, const calcu::machine::PeripheralId& id) {
    for (const auto& e : m.plugged().byPlace)
        if (e.place == at({place}) && e.peripheral == id) return true;
    return false;
}

// A preset of the stand-in: test-seg with the UART in `aux`.
TestPresetLoader::Preset segWithUart() {
    TestPresetLoader::Preset p;
    p.plan = MachinePlan{mt::kSeg, std::nullopt, {plug("aux", mt::kUart)}, nullptr};
    return p;
}
TestPresetLoader::Preset dotV2() {
    TestPresetLoader::Preset p;
    p.plan = MachinePlan{mt::kDot, VariantId{"V2"}, {}, nullptr};
    return p;
}
} // namespace

TEST(startup_model_named) {
    RigOptions o;
    o.settings = "[startup]\nmodel = test-dot\nlast-model = test-seg\n";
    Rig r(o);
    CHECK(r.done(r.startCall));
    CHECK(r.machine() && r.machine()->model() == mt::kDot);
}

TEST(last_gives_last_model) {
    RigOptions o;
    o.settings = "[startup]\nmodel = last\nlast-model = test-dot\n";
    Rig r(o);
    CHECK(r.machine() && r.machine()->model() == mt::kDot);
}

TEST(nothing_recorded_gives_fallback) {
    RigOptions o;
    o.settings = "";
    Rig r(o);
    CHECK(r.machine() && r.machine()->model() == mt::kSeg);   // the product's fallback model
    // The last used model is kept in [startup] last-model.
    CHECK(calcu::testing::readText(r.iniPath).find("last-model = test-seg") != std::string::npos);
    Rig none;   // defaults only
    CHECK(none.machine() && none.machine()->model() == mt::kSeg);
}

TEST(startup_preset_loaded) {
    TestPresetLoader loader;
    loader.presets["seg.preset.yaml"] = segWithUart();
    RigOptions o;
    o.settings = "[preset]\ntest-seg = seg.preset.yaml\n";
    o.loader = &loader;
    Rig r(o);
    CHECK(r.done(r.startCall));
    CHECK_EQ(loader.calls.size(), std::size_t{1});
    if (!loader.calls.empty()) {
        CHECK_EQ(loader.calls[0].first, std::string("seg.preset.yaml"));
        CHECK(loader.calls[0].second.startup && loader.calls[0].second.model == mt::kSeg);
    }
    CHECK(r.machine() && holds(*r.machine(), "aux", mt::kUart) && !holds(*r.machine(), "printer", mt::kPrinter));
    CHECK_EQ(r.product.defaultsAsked, 0);
    CHECK(r.startup->control().lastBuild() && r.startup->control().lastBuild()->origin == BuildOrigin::StartupPreset);
    CHECK(r.notices().empty());
}

TEST(no_startup_preset_builtin_default) {
    TestPresetLoader loader;
    loader.presets["seg.preset.yaml"] = segWithUart();
    RigOptions o;
    o.settings = "[preset]\ntest-dot = seg.preset.yaml\n";   // only another model has one
    o.loader = &loader;
    Rig r(o);
    CHECK(loader.calls.empty());
    CHECK(r.machine() && holds(*r.machine(), "printer", mt::kPrinter));   // the machine comes from the startup preset
    CHECK(r.startup->control().lastBuild() && r.startup->control().lastBuild()->origin == BuildOrigin::Start);
}

TEST(no_loader_builtin_default) {
    RigOptions o;
    o.settings = "[preset]\ntest-seg = seg.preset.yaml\n";
    Rig r(o);
    CHECK(r.done(r.startCall));
    CHECK(r.machine() && holds(*r.machine(), "printer", mt::kPrinter));
    CHECK(r.notices().empty());
}

TEST(start_is_one_operation_busy_until_ready) {
    RigOptions o;
    o.hosting = Hosting::Paced;
    Rig r(o);
    CHECK(r.fe.busy() && r.fe.busy()->operationRuns);   // at once
    CHECK(r.reply(r.startCall) == nullptr);             // its reply at its end
    CHECK(r.machine() && !r.machine()->isKeyReady());
    r.callWhileBusy();
    CHECK(r.done(r.startCall));
    CHECK(r.fe.busy() && !r.fe.busy()->operationRuns);
    CHECK(r.machine() && r.machine()->isKeyReady());
    CHECK_EQ(r.product.builds(), 1);
}

TEST(one_build_when_model_named) {
    RigOptions o;
    o.start = false;
    Rig r(o);
    const CallId c = r.send("start", Value::object({{"model", "TEST-DOT"}}));
    CHECK(r.done(c));
    CHECK_EQ(r.product.builds(), 1);
    CHECK(r.machine() && r.machine()->model() == mt::kDot);
}

TEST(one_build_when_preset_named) {
    TestPresetLoader loader;
    loader.presets["dot.preset.yaml"] = dotV2();
    RigOptions o;
    o.start = false;
    o.loader = &loader;
    Rig r(o);
    const CallId c = r.send("start", Value::object({{"preset", "dot.preset.yaml"}}));
    CHECK(r.done(c));
    CHECK_EQ(r.product.builds(), 1);
    CHECK_EQ(loader.calls.size(), std::size_t{1});
    if (!loader.calls.empty()) CHECK(!loader.calls[0].second.startup && loader.calls[0].second.model == mt::kDot);   // the preset's
    CHECK(r.machine() && r.machine()->variant() == std::optional<VariantId>(VariantId{"V2"}));
}

// A preset for a family: the startup model where it is of it, else one of the
// family; a model the start names stays.
TEST(preset_of_another_family_starts_a_model_of_it) {
    TestPresetLoader loader;
    TestPresetLoader::Preset dot, both;
    dot.plan.model = mt::kDot;
    dot.family = {mt::kDot};
    both.plan.model = mt::kDot;
    both.family = {mt::kDot, mt::kSeg};
    loader.presets["dot"] = dot;
    loader.presets["both"] = both;
    auto started = [&](Value args) {
        RigOptions o;
        o.start = false;
        o.loader = &loader;
        loader.calls.clear();
        Rig r(o);
        CHECK(r.done(r.send("start", std::move(args))));
        CHECK(r.notices().empty() && r.product.builds() == 1);
        CHECK(loader.calls.size() == 1 && r.machine());
        return r.machine() ? r.machine()->model().value : std::string();
    };
    CHECK_EQ(started(Value::object({{"preset", "dot"}})), std::string("test-dot"));
    CHECK_EQ(started(Value::object({{"preset", "both"}})), std::string("test-seg"));
    CHECK_EQ(started(Value::object({{"preset", "both"}, {"model", "test-dot"}})), std::string("test-dot"));
}

TEST(unknown_model_notice_and_startup_model) {
    RigOptions o;
    o.start = false;
    Rig r(o);
    const CallId c = r.send("start", Value::object({{"model", "TI-59"}}));
    CHECK(r.done(c));
    const auto n = r.notices();
    CHECK(n.size() == 1 && n[0] == "There is no model \"TI-59\"; the startup model is used.");
    CHECK(r.machine() && r.machine()->model() == mt::kSeg);
    CHECK_EQ(r.product.builds(), 1);
}

TEST(second_start_refused) {
    Rig r;
    const CallId again = r.send("start");
    CHECK(!r.done(again));
    CHECK_EQ(r.reason(again), std::string(kStartedAlready));
    CHECK_EQ(r.product.builds(), 1);
}

TEST(preset_gone_unreadable_or_other_model_gives_default_and_notice) {
    TestPresetLoader loader;
    TestPresetLoader::Preset broken = segWithUart();
    broken.script = TestPresetLoader::Script::Unreadable;
    loader.presets["bad.preset.yaml"] = broken;
    loader.presets["dot.preset.yaml"] = dotV2();
    const std::pair<const char*, const char*> cases[] = {
        {"gone.preset.yaml", "the file gone.preset.yaml is gone"},
        {"bad.preset.yaml", "the file bad.preset.yaml cannot be read"},
        {"dot.preset.yaml", "it is for the test-dot"},
    };
    for (const auto& [ref, why] : cases) {
        RigOptions o;
        o.settings = std::string("[preset]\ntest-seg = ") + ref + "\n";
        o.loader = &loader;
        Rig r(o);
        CHECK(r.done(r.startCall));
        CHECK(r.machine() && r.machine()->model() == mt::kSeg && holds(*r.machine(), "printer", mt::kPrinter));
        CHECK_EQ(r.product.builds(), 1);
        const auto n = r.notices();
        CHECK_EQ(n.size(), std::size_t{1});
        if (!n.empty())
            CHECK_EQ(n[0], "The startup preset of the test-seg could not be loaded: " + std::string(why) +
                               ". The test-seg starts as its built-in default machine.");
    }
}

TEST(last_built_by_preset_uses_its_startup_preset) {
    TestPresetLoader loader;
    loader.presets["dot.preset.yaml"] = dotV2();
    TestPresetLoader::Preset start = dotV2();
    start.plan.variant = VariantId{"V1"};
    loader.presets["dot-start.preset.yaml"] = start;
    std::string ini;
    {
        RigOptions o;
        o.settings = "[startup]\nmodel = last\n[preset]\ntest-dot = dot-start.preset.yaml\n";
        o.loader = &loader;
        o.start = false;
        Rig first(o);
        CHECK(first.done(first.send("start", Value::object({{"preset", "dot.preset.yaml"}}))));   // a preset builds the test-dot
        ini = first.iniPath;
        first.folder_.write("keep", "");   // the folder stays while `first` lives
        // The second start reads the same file.
        loader.calls.clear();
        RigOptions again;
        again.iniPath = ini;
        again.loader = &loader;
        Rig second(again);
        CHECK(second.machine() && second.machine()->model() == mt::kDot);
        CHECK_EQ(loader.calls.size(), std::size_t{1});
        if (!loader.calls.empty()) CHECK_EQ(loader.calls[0].first, std::string("dot-start.preset.yaml"));
        CHECK(second.machine() && second.machine()->variant() == std::optional<VariantId>(VariantId{"V1"}));
    }
}

TEST(preset_fails_while_running_machine_stays_notice) {
    TestPresetLoader loader;
    TestPresetLoader::Preset failing = segWithUart();
    failing.script = TestPresetLoader::Script::FailAfterBuild;
    loader.presets["fail.preset.yaml"] = failing;
    RigOptions o;
    o.settings = "[preset]\ntest-seg = fail.preset.yaml\n";
    o.loader = &loader;
    Rig r(o);
    CHECK(r.done(r.startCall));
    CHECK(r.machine() && holds(*r.machine(), "aux", mt::kUart));   // as far as the preset built it
    CHECK_EQ(r.product.defaultsAsked, 0);
    CHECK_EQ(r.product.builds(), 1);
    const auto n = r.notices();
    CHECK(n.size() == 1 && n[0] == "The startup preset of the test-seg stopped: the tape broke.");
}

// [rom] <model>: the variant of the start and of a switch to the model, also
// with a startup preset that names none; one that names its own keeps it.
TEST(rom_setting_at_start_switch_and_startup_preset) {
    const std::optional<VariantId> v1 = VariantId{"V1"}, v2 = VariantId{"V2"};
    RigOptions o;
    o.settings = "[startup]\nmodel = test-dot\n[rom]\ntest-dot = V2\n";
    Rig r(o);
    CHECK(r.machine() && r.machine()->variant() == v2);
    CHECK(r.notices().empty());

    TestPresetLoader loader;
    loader.presets["none"].plan = MachinePlan{mt::kDot, std::nullopt, {}, nullptr};
    loader.presets["own"].plan = MachinePlan{mt::kDot, v1, {}, nullptr};
    for (const auto& [preset, want] : {std::pair{"none", v2}, std::pair{"own", v1}}) {
        RigOptions p;
        p.settings = std::string("[rom]\ntest-dot = V2\n[preset]\ntest-dot = ") + preset + "\n";
        p.loader = &loader;
        Rig s(p);
        CHECK(s.machine() && s.machine()->model() == mt::kSeg);
        CHECK(s.done(s.send("model", Value::object({{"name", "test-dot"}}))));
        CHECK(s.machine() && s.machine()->variant() == want);
        // The setting never touches the running machine.
        CHECK(s.settings->set("rom", "test-dot", "").ok);
        s.call();
        CHECK(s.machine() && s.machine()->variant() == want);
    }
}

// A preset the start names is the user's: it does not follow [rom], neither
// its own model's nor the startup model's.
TEST(rom_setting_not_for_a_preset_the_start_names) {
    TestPresetLoader loader;
    loader.presets["dot"].plan = MachinePlan{mt::kDot, std::nullopt, {}, nullptr};
    loader.presets["seg"].plan = MachinePlan{mt::kSeg, std::nullopt, {}, nullptr};
    for (const auto& [preset, model] : {std::pair{"dot", mt::kDot}, std::pair{"seg", mt::kSeg}}) {
        RigOptions o;
        o.settings = "[startup]\nmodel = test-dot\n[rom]\ntest-dot = V2\n";
        o.loader = &loader;
        o.start = false;
        Rig r(o);
        CHECK(r.done(r.send("start", Value::object({{"preset", preset}}))));
        CHECK(r.notices().empty());
        CHECK(r.machine() && r.machine()->model() == model && r.machine()->variant() != VariantId{"V2"});
    }
}
