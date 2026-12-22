// The DAP server (library/dap/) on Calc-U-1600 -- the part (listening,
// status, held messages, ending) and the session (set-up, Build & Load, requests, events) -- driven through a test
// transport (bytes in and out, on the test's thread) in a session of
// app/tests/SessionFixture.hpp, one host call at a time. The ten scenarios of
// tools/dap_smoke.py --product c1600 run against the harness as CalcU1600DapSmoke.
// A program of its own (CalcU1600DapTests), so that CalcU1600CoreTests' Frequent budget
// stays as it is.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "SessionFixture.hpp"
#include "app/HarnessProduct.hpp"
#include "presets/Reader.hpp"
#include "TestHarness.hpp"
#include "Debug/AttachKeys.hpp"
#include "dap/DapConfig.hpp"
#include "sessions/Args.hpp"
#include "sessions/Json.hpp"
#include "testing/Files.hpp"
#include "dap/DapPart.hpp"
#include "dap/DapSession.hpp"
#include "dap/DapWire.hpp"
#include "dap/tests/DapTestClient.hpp"
#include "debugger/DebuggerPart.hpp"
#include "debugger/RunControl.hpp"
#include "startup/StartupPart.hpp"

namespace {

namespace fs = std::filesystem;
namespace sessions = calcu::sessions;
using sessionfixture::SessionFixture;
using calcu::dap::Value;

const char* kMemtestBin = "tests/fixtures/cuasm/memtest.bin";
const char* kMemtestListing = "tests/fixtures/cuasm/memtest.dbg.json";
const char* kMemtestAsm = "tests/fixtures/cuasm/memtest.asm";
const char* kPc1500Preset = "examples/startup/default-pc1500.pc1500";
const char* kPc1500aPreset = "examples/startup/default-pc1500a.pc1500a";

using calcu::dap::test::obj;
using calcu::dap::test::TestTransport;
using calcu::dap::test::Top;
using calcu::dap::test::lineOf;

// A DAP client over the test transport, with the fixture's DAP and debugger parts.
struct Client : calcu::dap::test::Client<SessionFixture> {
    explicit Client(SessionFixture& f)
        : calcu::dap::test::Client<SessionFixture>(f, *f.part().dapPart(), f.part().debuggerPart().runControl(), 32168, "c1600") {}
};

Value memtestProgram(const char* after) {
    return obj({{"bin", Value(fs::absolute(kMemtestBin).string())},
                {"listing", Value(fs::absolute(kMemtestListing).string())},
                {"address", Value("0x40C5")},
                {"after", Value(after)}});
}

bool started(SessionFixture& fx, const char* model = "PC-1500A") {
    fx.start(model);
    return fx.part().machine() != nullptr;
}

TEST(listens_on_127_0_0_1_by_setting_or_run_port) {
    SessionFixture fx;
    fx.open();
    calcu::dap::DapPart* part = fx.part().dapPart();
    CHECK(part != nullptr);   // in the app layer of a native host
    if (!part) return;
    TestTransport t;
    part->setTransport(&t);
    CHECK(!t.listening);   // dap-enabled is off by default
    CHECK_EQ(part->status().status, std::string("Off"));
    fx.settings.file().set("debug", "dap-enabled", "true");
    fx.settings.file().set("debug", "dap-port", "40001");
    fx.call();   // the settings changed: the part follows at the next call
    CHECK(t.listening && *t.listening == 40001);
    CHECK_EQ(part->status().status, std::string("Listening on 127.0.0.1:40001"));
    CHECK(!part->setRunPort(40002));   // --dap: for this run, no setting changed
    CHECK(t.listening && *t.listening == 40002);
    CHECK_EQ(fx.settings.file().integer("debug", "dap-port"), 40001);
    part->setTransport(nullptr);
}

TEST(port_taken_status_says_so) {
    SessionFixture fx;
    fx.open();
    TestTransport t;
    t.refuse = "Address already in use";
    fx.part().dapPart()->setTransport(&t);
    fx.part().dapPart()->setRunPort(40003);
    CHECK_EQ(fx.part().dapPart()->status().status, std::string("Port 40003 not available: Address already in use"));
    fx.part().dapPart()->setTransport(nullptr);
}

TEST(second_client_told_and_closed) {
    SessionFixture fx;
    fx.open();
    Client c(fx);
    // The host closes a second connection after these bytes (Qt6: DapSocket,
    // the harness: LocalStream).
    calcu::dap::DapReader r;
    r.feed(c.t.busy);
    const auto body = r.next();
    CHECK(body && body->find("Calc-U-1600 already has a debugger attached") != std::string::npos);
    CHECK(body && body->find("\"event\":\"output\"") != std::string::npos);
}

TEST(status_texts_on_the_topic) {
    SessionFixture fx;
    fx.open();
    Client c(fx);
    fx.call();
    auto status = [&] {
        const auto* s = fx.state<calcu::dap::DapStatus>(calcu::dap::kDapTopic);
        return s ? s->status : std::string("(none)");
    };
    CHECK_EQ(status(), std::string("Listening on 127.0.0.1:32168"));
    c.connect();
    fx.call();
    CHECK_EQ(status(), std::string("Client connected on 127.0.0.1:32168"));
    const auto* s = fx.state<calcu::dap::DapStatus>(calcu::dap::kDapTopic);
    CHECK(s && s->client && s->port == 32168);
    c.gone();
    fx.call();
    CHECK_EQ(status(), std::string("Listening on 127.0.0.1:32168"));
}

TEST(port_out_of_range_not_listening) {
    SessionFixture fx;
    fx.open();
    TestTransport t;
    fx.settings.file().set("debug", "dap-enabled", "true");   // also over the setting: off for the run
    fx.part().dapPart()->setTransport(&t);
    CHECK(t.listening);
    const sessions::ReplyMessage r = fx.run(calcu::dap::kDapPortCommand, sessions::Value::object({{"port", 80}}));
    CHECK(!r.done && r.reason == calcu::dap::kPortRange);
    CHECK(!t.listening);
    CHECK_EQ(fx.part().dapPart()->status().status, std::string("Off"));
    fx.call();
    bool noticed = false;
    for (const auto& n : fx.notices()) noticed = noticed || n == calcu::dap::kPortRange;
    CHECK(noticed);
    fx.part().dapPart()->setTransport(nullptr);
}

// ── The start of a DAP session ───────────────────────────────────────────

TEST(initialize_pauses_configuration_done_resumes) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    CHECK(c.event("initialized").has_value());
    fx.runFor(0.1);
    CHECK(c.rc().paused());
    c.request("attach");
    CHECK(c.rc().paused());   // the set-up leaves it paused
    c.request("configurationDone");
    fx.call();
    CHECK(!c.rc().paused());
    CHECK_EQ(c.count("stopped"), 0);   // neither pause is told
}

// After `initialized`, <p>/hello tells who answers: the product, its
// version and the preset format, the facts of the harness's `about`
// (docs/DAP.md, Events), so that a client can tell an app too old for it.
TEST(hello_after_initialized) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.pump();
    std::vector<std::string> names;
    for (const Value& e : c.events) names.push_back(calcu::sessions::textOf(e, "event"));
    const auto at = std::find(names.begin(), names.end(), "initialized");
    CHECK(at != names.end() && at + 1 != names.end() && *(at + 1) == "c1600/hello");
    const std::optional<Value> hello = c.event("c1600/hello");
    CHECK(hello.has_value());
    if (!hello) return;
    CHECK_EQ(calcu::sessions::textOf(*hello, "product"), std::string("Calc-U-1600"));
    CHECK_EQ(calcu::sessions::textOf(*hello, "version"), std::string(cu1600::makeHarnessProduct()->version()));
    CHECK_EQ(calcu::sessions::textOf(*hello, "dapVersion"), std::string(calcu::dap::kDapVersion));
    CHECK_EQ(calcu::sessions::intOf(*hello, "presetFormat", -1), std::int64_t{calcu::presets::kPresetFormat});
    CHECK_EQ(c.count("c1600/hello"), 0);   // once
}

// `model`: the machine to debug on where no preset sets one up.
TEST(model_without_a_preset) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"model", Value("PC-1500")}}));
    CHECK(fx.part().machine() && fx.part().machine()->model().value == "PC-1500");
    const Value bad = c.request("attach", obj({{"model", Value("PC-1403")}}));
    CHECK(!calcu::sessions::boolOf(bad, "success"));
    CHECK(fx.part().machine() && fx.part().machine()->model().value == "PC-1500");
}

TEST(stop_on_entry_stays_paused_entry) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"stopOnEntry", Value(true)}}));
    c.request("configurationDone");
    const auto stop = c.event("stopped");
    CHECK(stop && calcu::sessions::textOf(*stop, "reason") == "entry" && calcu::sessions::boolOf(*stop, "allThreadsStopped"));
    CHECK(c.rc().paused());
}

TEST(project_block_is_the_base_keys_win) {
    SessionFixture fx;
    fx.open();
    const fs::path project = fx.root / "debug.pc1500";
    {
        std::ofstream f(project);
        f << "format-version: 2\nmodel: PC-1500\ndebug:\n  stopOnEntry: true\n  command: RUN\n"
             "  program:\n    bin: a.bin\n    address: &4000\n    after: call\n"
             "  listings:\n    - a.dbg.json\n  romSources: roms\n";
    }
    const Value args = obj({{"project", Value(project.string())},
                            {"command", Value("CALL &4000")},
                            {"program", obj({{"after", Value("none")}})},
                            {"listings", Value(Value::Array{Value("b.dbg.json")})},
                            {"romSources", Value("/b")},
                            {"vscodeKey", Value(1)}});
    Value config;
    std::string error;
    CHECK(calcu::dap::effectiveConfig(args, fx.part().presetsPart().readSetup(), &fx.part().presetBundle(), &config, &error));
    CHECK_EQ(calcu::sessions::textOf(config, "preset"), project.string());   // `project` is the preset
    CHECK_EQ(calcu::sessions::textOf(config, "command"), std::string("CALL &4000"));   // the client's key wins
    CHECK(calcu::sessions::boolOf(config, "stopOnEntry"));
    const Value* program = config.find("program");
    CHECK(program && calcu::sessions::textOf(*program, "after") == "none");   // merged key by key
    CHECK(program && calcu::sessions::textOf(*program, "address") == "&4000");
    CHECK(program && calcu::sessions::textOf(*program, "bin").find("a.bin") != std::string::npos);
    const Value* listings = config.find("listings");
    CHECK(listings && listings->elements() && listings->elements()->size() == 2);   // added
    const Value* folders = config.find("romSources");   // added, the block's beside the preset
    CHECK(folders && folders->elements() && folders->elements()->size() == 2);
    if (folders && folders->elements() && !folders->elements()->empty()) {
        const std::string* first = folders->elements()->front().string();
        CHECK(first && *first == (fx.root / "roms").string());
    }
    // A launch configuration's own `preset` wins over the project.
    const Value own = obj({{"project", Value(project.string())}, {"preset", Value("other.pc1500")}});
    CHECK(calcu::dap::effectiveConfig(own, fx.part().presetsPart().readSetup(), &fx.part().presetBundle(), &config, &error));
    CHECK_EQ(calcu::sessions::textOf(config, "preset"), std::string("other.pc1500"));
}

TEST(unknown_key_passed_over_numbers_by_preset_rule_bare_hex_refused) {
    std::string error;
    CHECK(calcu::dap::checkAttach(obj({{"vscodeKey", Value("x")}, {"stopOnEntry", Value(true)}}),
                                   debug::attach::kBlockKeys, debug::attach::kTables, &error));
    std::uint32_t n = 0;
    CHECK(calcu::dap::numberOf(Value("&40C5"), 0xFFFF, &n) && n == 0x40C5);
    CHECK(calcu::dap::numberOf(Value("0x40C5"), 0xFFFF, &n) && n == 0x40C5);
    CHECK(calcu::dap::numberOf(Value("16581"), 0xFFFF, &n) && n == 16581);
    CHECK(calcu::dap::numberOf(Value(16581), 0xFFFF, &n) && n == 16581);
    CHECK(!calcu::dap::numberOf(Value("40C5"), 0xFFFF, &n));
    CHECK(!calcu::dap::checkAttach(obj({{"address", Value("40C5")}}), debug::attach::kProgramKeys, debug::attach::kTables, &error));
    CHECK(error.rfind("Bad \"address\": ", 0) == 0);
}

TEST(bad_key_refused_with_reason) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach");
    const std::string bin = fs::absolute(kMemtestBin).string();
    CHECK(c.refusal("attach", obj({{"program", obj({{"listing", Value("x.dbg.json")}})}})).rfind("Bad \"bin\"", 0) == 0);
    CHECK(c.refusal("c1600/load", obj({{"bin", Value(bin)}, {"after", Value("foo")}})).rfind("Bad \"after\"", 0) == 0);
    CHECK(c.refusal("c1600/load", obj({{"bin", Value(bin)}, {"cpu", Value("x86")}})).rfind("Bad \"cpu\"", 0) == 0);
    CHECK(c.refusal("c1600/load", obj({{"bin", Value(bin)}, {"slot", Value(2)}})).rfind("Bad \"slot\": not a key of \"program\":", 0) == 0);
    CHECK(c.refusal("restart", obj({{"arguments", obj({{"reset", Value("sometimes")}})}})).rfind("Bad \"reset\"", 0) == 0);
}

// ── The set-up and Build & Load ──────────────────────────────────────────

TEST(boot_debug_with_program_refused) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    const std::string why = c.refusal("attach", obj({{"boot", Value("debug")}, {"program", memtestProgram("none")}}));
    CHECK(why.find("\"boot\": \"debug\"") != std::string::npos);
    CHECK(c.refusal("attach", obj({{"boot", Value("debug")}, {"command", Value("RUN")}})).find("\"boot\"") != std::string::npos);
}

TEST(preset_loaded_then_paused_command_typed_when_running) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"preset", Value(fs::absolute(kPc1500Preset).string())}, {"command", Value("PRINT 6*7")}}));
    CHECK(fx.part().machine() && fx.part().machine()->model().value == "PC-1500");   // the preset's machine
    CHECK(c.rc().paused());
    fx.runFor(0.5);
    CHECK(fx.screen().find("42") == std::string::npos);   // not typed while paused
    c.request("configurationDone");
    fx.runUntilTyped(10);
    fx.runFor(1);
    CHECK(fx.screen().find("42") != std::string::npos);
}

// A bus ROM entered by the project's `command`: no key of it goes down in the
// set-up, so the time the client takes before configurationDone (the paused
// machine lets a held key's hold pass in host time) loses none of it.
TEST(bus_rom_command_typed_whole_after_a_slow_configuration_done) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    const fs::path project = fx.root / "debug.pc1500a";
    const std::string rom = fs::absolute("tests/fixtures/cuasm/busrom").string();
    {
        std::ofstream f(project);
        f << "format-version: 2\nmodel: PC-1500A\nbus-rom:\n  - file: " << rom << ".bin\n    address: 0x8000\n"
          << "debug:\n  command: CALL &8000\n  listings:\n    - " << rom << ".dbg.json\n";
    }
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"project", Value(project.string())}}));
    const Value bps = c.request("setFunctionBreakpoints", obj({{"breakpoints", Value(Value::Array{obj({{"name", Value("BUSHIT")}})})}}));
    const Value* list = bps.find("breakpoints");
    CHECK(list && list->elements() && !list->elements()->empty() && calcu::sessions::boolOf(list->elements()->front(), "verified"));
    fx.runFor(0.5);   // the client is slow to send configurationDone
    c.request("configurationDone");
    CHECK_EQ(c.stopReason(), std::string("breakpoint"));
}

// A cuasm program without `.entry` (callx: CALL &7C01,X) is loaded only, its
// `.usage` told; the person starts it, and its `.breakpoint` stops once.
TEST(no_entry_loaded_only_usage_told_breakpoint_stops_once) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    const std::string stem = fs::absolute("tests/fixtures/cuasm/callx").string();
    c.request("attach", obj({{"preset", Value(fs::absolute(kPc1500aPreset).string())},
                             {"program", obj({{"bin", Value(stem + ".bin")},
                                              {"listing", Value(stem + ".dbg.json")},
                                              {"after", Value("stopOnEntry")}})}}));
    CHECK(c.said("Loaded callx.bin at 7C01-7C05"));
    CHECK(!c.said("start with"));
    CHECK(c.said("No .entry: the debugger does not start it. Start it yourself:"));
    CHECK(c.said("  X=[a number]: CALL &7C01,X"));
    CHECK(c.said("Stops once at 7C01 (.breakpoint)"));
    c.request("configurationDone");
    fx.runFor(1);
    CHECK_EQ(c.count("stopped"), 0);   // nothing was typed
    fx.typeLine("X=5");
    fx.runUntilTyped(10);
    fx.runFor(0.5);
    fx.typeLine("CALL &7C01,X");
    fx.runUntilTyped(10);
    CHECK_EQ(c.stopReason(), std::string("breakpoint"));
    CHECK_EQ(c.top().line, 8);   // START
    c.request("continue", obj({{"threadId", Value(1)}}));
    fx.runFor(1);
    fx.typeLine("CALL &7C01,X");   // the second run does not stop
    fx.runUntilTyped(10);
    fx.runFor(1);
    CHECK_EQ(c.count("stopped"), 0);   // none since the one stopReason() took
    fx.typeLine("X");
    fx.runUntilTyped(10);
    fx.runFor(1);
    CHECK(fx.screen().find("7") != std::string::npos);   // 5, plus one per run
}

// callx's cuasm record as VS Code sends it (debugInfo), with the modules
// `mem` names ({"mem": ["ce155"]}) and the machines `machines` names.
Value callxInMemory(Value mem, const std::vector<std::string>& machines = {"pc1500a"}) {
    const std::optional<Value> parsed =
        calcu::sessions::parseJson(calcu::testing::readText(fs::absolute("tests/fixtures/cuasm/callx.dbg.json")));
    Value::Object record = parsed ? calcu::sessions::membersOf(*parsed) : Value::Object{};
    calcu::sessions::put(record, "mem", std::move(mem));
    // The output's bytes in the record, as cuasm's request answer has them.
    const std::string bytes = calcu::testing::readText(fs::absolute("tests/fixtures/cuasm/callx.bin"));
    if (const Value* outputs = calcu::sessions::member(*parsed, "outputs"); outputs && outputs->elements()) {
        Value::Array withData;
        for (const Value& o : *outputs->elements()) {
            Value::Object one = calcu::sessions::membersOf(o);
            calcu::sessions::put(one, "data", Value(calcu::sessions::base64(bytes)));
            withData.push_back(Value(std::move(one)));
        }
        calcu::sessions::put(record, "outputs", Value(std::move(withData)));
    }
    calcu::sessions::put(record, "machines", calcu::sessions::textsValue(machines));
    return obj({{"debugInfo", Value(std::move(record))},
                {"debugInfoDir", Value(fs::absolute("tests/fixtures/cuasm").string())},
                {"after", Value("stopOnEntry")}});
}

Value memList(const char* slot, const char* name) {
    return obj({{slot, Value(Value::Array{Value(name)})}});
}

TEST(source_mem_plugged_into_a_preset_without_modules) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"preset", Value(fs::absolute("tests/fixtures/dap/modules/plain.pc1500a").string())},
                             {"program", callxInMemory(memList("mem", "ce155"))}}));
    CHECK(c.said("with the source's .mem ce155"));
    CHECK(c.said("Loaded callx"));
    CHECK_EQ(fx.part().slotModuleName(1), std::string("CE-155"));
}

TEST(source_mem_replaces_the_presets_module) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    // The bundled startup preset puts a CE-163F into slot 1.
    c.request("attach", obj({{"preset", Value(fs::absolute(kPc1500aPreset).string())},
                             {"program", callxInMemory(memList("mem", "ce161"))}}));
    CHECK(c.said("Loaded callx"));
    CHECK_EQ(fx.part().slotModuleName(1), std::string("CE-161"));
}

TEST(no_source_mem_no_module) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"preset", Value(fs::absolute("tests/fixtures/dap/modules/plain.pc1500a").string())},
                             {"program", callxInMemory(Value(Value::Object{}))}}));
    CHECK(c.said("Loaded callx"));
    CHECK(!c.said("with the source's"));
    CHECK(fx.part().slotModuleName(1).empty());
}

TEST(source_mem_the_model_does_not_take_refused) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    const std::string preset = fs::absolute("tests/fixtures/dap/modules/plain.pc1500a").string();
    std::string why = c.refusal("attach", obj({{"preset", Value(preset)}, {"program", callxInMemory(memList("mem", "ce1600m"))}}));
    CHECK(why.find("Clean start failed") != std::string::npos);
    CHECK(why.find("CE-1600M, which does not fit slot-1 of the PC-1500A") != std::string::npos);
    why = c.refusal("attach", obj({{"preset", Value(preset)}, {"program", callxInMemory(memList("mem", "ce999"))}}));
    CHECK(why.find("names ce999, a module Calc-U-1600 does not have") != std::string::npos);
    why = c.refusal("attach", obj({{"preset", Value(preset)}, {"program", callxInMemory(memList("mem2", "ce161"))}}));
    CHECK(why.find("takes .mem, not the source's .mem1 or .mem2") != std::string::npos);
}

TEST(source_mem1_and_mem2_fill_the_pc1600_slots) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx, "PC-1600"));
    Client c(fx);
    c.begin();
    const Value mem = obj({{"mem1", Value(Value::Array{Value("ce1600m")})}, {"mem2", Value(Value::Array{Value("cus256"), Value("ce161")})}});
    c.request("attach", obj({{"preset", Value(fs::absolute("tests/fixtures/dap/modules/plain.pc1600").string())},
                             {"program", callxInMemory(mem, {})}}));
    CHECK(c.said("with the source's .mem1 ce1600m, .mem2 cus256"));
    CHECK_EQ(fx.part().slotModuleName(1), std::string("CE-1600M"));
    CHECK_EQ(fx.part().slotModuleName(2), std::string("256K custom"));
}

TEST(reset_stops_at_the_reset_vector_over_when_it_stops) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"reset", Value("allReset")}, {"stopOnEntry", Value(true)}}));   // answered: the reset is over
    c.request("configurationDone");
    CHECK_EQ(c.stopReason(), std::string("entry"));
    const Value st = c.request("stackTrace", obj({{"threadId", Value(1)}, {"levels", Value(1)}}));
    const Value* frames = st.find("stackFrames");
    CHECK(frames && frames->elements() &&
          calcu::sessions::textOf(frames->elements()->front(), "instructionPointerReference") == "0xE000");
    // Then stepping and breakpoints work normally.
    CHECK(!c.stoppedBy("stepIn", {{"granularity", Value("instruction")}}).empty());
}

TEST(listings_bound_to_their_cpu_with_qualifier_told) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    // memtest's listing on a machine that does not hold memtest: bound, and
    // the client told how many lines differ.
    c.request("attach", obj({{"listings", Value(Value::Array{obj({{"path", Value(fs::absolute(kMemtestListing).string())},
                                                                   {"cpu", Value("lh5801")}})})}}));
    CHECK(c.said("lines don't match memory"));
}

TEST(build_and_load_entry_and_call_in_setup_waits_for_configuration_done) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"preset", Value(fs::absolute(kPc1500Preset).string())}, {"program", memtestProgram("call")}}));
    CHECK(c.said("Clean start: preset"));
    CHECK(c.said("Loaded memtest.bin at 40C5-417C; start with CALL &40C5"));
    const std::string asmPath = fs::absolute(kMemtestAsm).string();
    const Value bps = c.request("setBreakpoints", obj({{"source", obj({{"path", Value(asmPath)}})},
                                                        {"breakpoints", Value(Value::Array{obj({{"line", Value(74)}})})}}));
    const Value* list = bps.find("breakpoints");
    CHECK(list && list->elements() && calcu::sessions::boolOf(list->elements()->front(), "verified"));
    fx.runFor(1);
    CHECK_EQ(c.count("stopped"), 0);   // nothing runs before configurationDone, so no breakpoint near the entry is missed
    c.request("configurationDone");
    CHECK_EQ(c.stopReason(), std::string("breakpoint"));   // the breakpoint at the entry is not missed
    CHECK_EQ(c.top().line, 74);
}

TEST(entry_rules_and_headerless_without_address) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"preset", Value(fs::absolute(kPc1500Preset).string())}}));
    const std::string bin = fs::absolute(kMemtestBin).string(), listing = fs::absolute(kMemtestListing).string();
    // No address: the lowest listing line with bytes; the listing's ENTRY.
    Value b = c.request("c1600/load", obj({{"bin", Value(bin)}, {"listing", Value(listing)}, {"cleanStart", Value(false)}}));
    CHECK_EQ(calcu::sessions::textOf(b, "start"), std::string("0x40C5"));
    CHECK_EQ(calcu::sessions::textOf(b, "entry"), std::string("0x40C5"));
    b = c.request("c1600/load",
                  obj({{"bin", Value(bin)}, {"listing", Value(listing)}, {"entry", Value("MEMTEST")}, {"cleanStart", Value(false)}}));
    CHECK_EQ(calcu::sessions::textOf(b, "entry"), std::string("0x40CC"));
    CHECK_EQ(calcu::sessions::textOf(b, "call"), std::string("CALL &40CC"));
    b = c.request("c1600/load", obj({{"bin", Value(bin)}, {"entry", Value(0x40D0)}, {"address", Value("&40C5")},
                                         {"cleanStart", Value(false)}}));
    CHECK_EQ(calcu::sessions::textOf(b, "entry"), std::string("0x40D0"));
    // Headerless, no address, no listing.
    const std::string why = c.refusal("c1600/load", obj({{"bin", Value(bin)}, {"cleanStart", Value(false)}}));
    CHECK(why.find("needs an address") != std::string::npos && why.find("listing") != std::string::npos);
}

TEST(startup_preset_for_another_model_refused) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    fx.settings.file().set("preset", "PC-1500A", fs::absolute("tests/fixtures/presets/startup-pc1600.pc1600").string());
    Client c(fx);
    c.begin();
    c.request("attach");
    const std::string why = c.refusal("c1600/load", memtestProgram("none"));
    CHECK(why.rfind("Clean start failed: ", 0) == 0 && why.find("PC-1600") != std::string::npos);
}

TEST(rom_project_load_redoes_the_setup) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"preset", Value(fs::absolute(kPc1500Preset).string())}, {"stopOnEntry", Value(true)}}));
    c.request("configurationDone");
    CHECK(!c.stopReason().empty());
    const auto generation = fx.session().machineSession().generation();
    c.request("c1600/load");   // no program: the set-up again (the preset rebuilds the machine)
    CHECK(fx.session().machineSession().generation() != generation);
    const auto stop = c.event("stopped");   // and then as at configurationDone: stopOnEntry
    CHECK(stop && calcu::sessions::textOf(*stop, "reason") == "entry");
}

// ── Held messages, ending ────────────────────────────────────────────────

TEST(messages_held_during_an_operation_answered_in_order) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    const auto attach = c.send("attach", obj({{"preset", Value(fs::absolute(kPc1500Preset).string())}}));
    CHECK(fx.busy());   // the set-up is an operation of the session
    const auto threads = c.send("threads");
    const auto evaluate = c.send("evaluate", obj({{"expression", Value("1+1")}}));
    c.pump();
    CHECK(c.responses.empty());   // held while it runs
    const auto e = c.response(evaluate);
    const auto a = c.response(attach, 0);
    const auto t = c.response(threads, 0);
    CHECK(e && a && t);
    // Answered in the order of arrival: the server's seq of the responses.
    if (e && a && t) {
        CHECK(calcu::sessions::intOf(*a, "seq") < calcu::sessions::intOf(*t, "seq"));
        CHECK(calcu::sessions::intOf(*t, "seq") < calcu::sessions::intOf(*e, "seq"));
        CHECK(calcu::sessions::boolOf(*t, "success"));
    }
}

TEST(disconnect_closed_socket_and_dialog_end_the_session) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    calcu::debugger::BreakpointTable& table = fx.part().debuggerPart().runControl().table();
    auto dapBreakpoints = [&] {
        int n = 0;
        for (const auto& b : table.breakpoints()) n += b.setter == calcu::dap::kDapSetter;
        return n;
    };
    for (int way = 0; way < 3; ++way) {
        Client c(fx);
        c.begin();
        c.request("attach");
        c.request("setInstructionBreakpoints",
                  obj({{"breakpoints", Value(Value::Array{obj({{"instructionReference", Value("0xE2AA")}})})}}));
        CHECK(dapBreakpoints() == 1);
        CHECK(c.rc().paused());
        if (way == 0) {
            c.request("disconnect");
            CHECK(c.t.dropped == 1);
        } else if (way == 1) {
            c.gone();   // the socket closed
        } else {
            const sessions::ReplyMessage r = fx.run(calcu::dap::kDapDisconnectCommand);   // Settings ▸ Debugger ▸ Disconnect
            CHECK(r.done);
            CHECK(c.event("terminated", 0).has_value());
            CHECK(c.said("Disconnected from the app"));
        }
        fx.call();
        CHECK(dapBreakpoints() == 0);   // its breakpoints and watches are gone
        CHECK(!c.rc().paused());        // the machine runs on
        CHECK(!fx.part().dapPart()->hasClient());
    }
    CHECK_EQ(fx.run(calcu::dap::kDapDisconnectCommand).reason, std::string(calcu::dap::kNoClient));
}

TEST(request_finished_before_the_end) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.send("attach", obj({{"preset", Value(fs::absolute(kPc1500Preset).string())}}));
    CHECK(fx.busy());
    c.gone();   // while the set-up runs
    CHECK(c.rc().paused() || fx.busy());
    for (int i = 0; i < 3000 && fx.busy(); ++i) fx.call();
    CHECK(fx.part().machine() && fx.part().machine()->model().value == "PC-1500");   // finished
    fx.call();
    CHECK(!c.rc().paused());   // then the session ended
}

// ── A new machine ────────────────────────────────────────────────────────

TEST(model_switch_keeps_the_session_invalidated_and_line) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach");
    c.request("configurationDone");
    CHECK(fx.model("PC-1600"));
    fx.call();
    CHECK(c.event("invalidated", 10).has_value());
    CHECK(c.said("The machine was rebuilt; breakpoints re-applied."));
    const Value t = c.request("threads");
    const Value* list = t.find("threads");
    CHECK(list && list->elements() && list->elements()->size() == 2);   // the session goes on with the PC-1600
}

// ── Requests ─────────────────────────────────────────────────────────────

TEST(requests_memory_references_unsupported) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx, "PC-1600"));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"stopOnEntry", Value(true)}}));
    c.request("configurationDone");
    CHECK(!c.stopReason().empty());
    const Value t = c.request("threads");
    const Value* threads = t.find("threads");
    CHECK(threads && threads->elements() && threads->elements()->size() == 2);
    // Thread 2 (the LH5803) above the 16 bits, ME1 at 0x100000.
    CHECK_EQ(calcu::dap::memoryReference(2, 0x1234), std::string("0x21234"));
    CHECK_EQ(calcu::dap::memoryReference(1, 0x1234, true), std::string("0x101234"));
    int thread = 0;
    std::uint16_t addr = 0;
    bool me1 = false;
    CHECK(calcu::dap::parseMemoryReference("0x121234", &thread, &addr, &me1) && thread == 2 && addr == 0x1234 && me1);
    const Value st = c.request("stackTrace", obj({{"threadId", Value(1)}, {"levels", Value(3)}}));
    const Value* frames = st.find("stackFrames");
    CHECK(frames && frames->elements() && !frames->elements()->empty());
    const Value scopes = c.request("scopes", obj({{"frameId", Value(1000)}}));
    const Value vars = c.request("variables", obj({{"variablesReference", Value(1000 * 4 + 1)}}));
    const Value* v = vars.find("variables");
    bool banks = false;
    if (v && v->elements())
        for (const Value& x : *v->elements()) banks = banks || calcu::sessions::textOf(x, "name") == "Banks";
    CHECK(banks);
    const Value bankVars = c.request("variables", obj({{"variablesReference", Value(1000 * 4 + 3)}}));
    const Value* bv = bankVars.find("variables");
    CHECK(bv && bv->elements() && bv->elements()->size() == 4);   // the SC7852's four pages
    // writeMemory, readMemory, the memory event.
    c.request("writeMemory", obj({{"memoryReference", Value("0xC100")}, {"data", Value(calcu::sessions::base64("\x5A"))}}));
    CHECK(c.event("memory", 0).has_value());
    const Value mem = c.request("readMemory", obj({{"memoryReference", Value("0xC100")}, {"count", Value(1)}}));
    CHECK_EQ(calcu::sessions::unbase64(calcu::sessions::textOf(mem, "data")), std::string("\x5A"));
    const Value dis = c.request("disassemble", obj({{"memoryReference", Value("0x0000")}, {"instructionCount", Value(4)}}));
    const Value* ins = dis.find("instructions");
    CHECK(ins && ins->elements() && ins->elements()->size() == 4);
    CHECK_EQ(calcu::sessions::textOf(c.request("evaluate", obj({{"expression", Value("2+3*4")}})), "result"), std::string("0x0E (14)"));
    // An error names what is wrong.
    CHECK(c.refusal("evaluate", obj({{"expression", Value("nosuch + 1")}})).find("nosuch") != std::string::npos);
    // Only the registers of now can be changed.
    CHECK(!c.stoppedBy("stepIn", {{"granularity", Value("instruction")}}).empty());
    CHECK(c.refusal("setVariable", obj({{"variablesReference", Value(1001 * 4 + 1)}, {"name", Value("A")}, {"value", Value("1")}}))
              .find("live frame") != std::string::npos);
    CHECK(c.refusal("setVariable", obj({{"variablesReference", Value(1000 * 4 + 1)}, {"name", Value("A")}, {"value", Value("1")}}))
              .empty());
    CHECK_EQ(c.refusal("frobnicate"), std::string("Unsupported request 'frobnicate'"));
    (void)scopes;
}

// ── Events ───────────────────────────────────────────────────────────────

TEST(stopped_once_with_reason_ids_and_pause_from_elsewhere) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach");
    c.request("configurationDone");
    fx.runFor(0.2);
    // A pause from elsewhere (the harness, a preset): told once.
    fx.part().debuggerPart().runControl().pause(calcu::debugger::kCpu);
    const auto stop = c.event("stopped");
    CHECK(stop && calcu::sessions::textOf(*stop, "reason") == "pause");
    fx.runFor(0.2);
    CHECK_EQ(c.count("stopped"), 0);   // once
    const Value st = c.request("stackTrace", obj({{"threadId", Value(1)}, {"levels", Value(1)}}));
    const std::string pc = calcu::sessions::textOf(st.find("stackFrames")->elements()->front(), "instructionPointerReference");
    const Value bps = c.request("setInstructionBreakpoints",
                                obj({{"breakpoints", Value(Value::Array{obj({{"instructionReference", Value(pc)}})})}}));
    const std::int64_t id = calcu::sessions::intOf(bps.find("breakpoints")->elements()->front(), "id");
    c.request("continue", obj({{"threadId", Value(1)}}));
    const auto hit = c.event("stopped");
    CHECK(hit && calcu::sessions::textOf(*hit, "reason") == "breakpoint" && calcu::sessions::boolOf(*hit, "allThreadsStopped"));
    const Value* ids = hit ? hit->find("hitBreakpointIds") : nullptr;
    CHECK(ids && ids->elements() && calcu::sessions::intOf(Value::object({{"x", ids->elements()->front()}}), "x") == id);
}

// ── The server's own requests ────────────────────────────────────────────

TEST(reset_display_text_quit) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.connect();
    fx.runFor(0.5);
    // c1600/display-text without a DAP session (no initialize): the keys and
    // value forms of the harness's `display-text` (on, rows, indicators, notText).
    const Value text = c.request("c1600/display-text");
    const Value* rows = text.find("rows");
    CHECK(rows && rows->elements() && !rows->elements()->empty() && calcu::sessions::boolOf(text, "on"));
    CHECK(calcu::sessions::isArray(text.find("indicators")));
    CHECK(calcu::sessions::intOf(text, "notText", -1) >= 0);
    CHECK(!text.find("poweredOn") && !text.find("unparsed") && !text.find("status"));
    CHECK_EQ(c.refusal("c1600/screen"), std::string("Unsupported request 'c1600/screen'"));   // `c1600/screen` is no request
    c.request("initialize");
    c.request("attach");
    c.request("configurationDone");
    c.request("c1600/reset", obj({{"kind", Value("reset")}}));
    auto stop = c.event("stopped");
    CHECK(stop && calcu::sessions::textOf(*stop, "reason") == "entry" && c.rc().paused());
    c.request("c1600/reset", obj({{"kind", Value("allReset")}, {"stop", Value(false)}}));
    fx.call();
    CHECK(!c.rc().paused());   // `stop: false` runs on
    c.request("c1600/quit");
    CHECK_EQ(c.t.quits, 1);    // the program ends
    CHECK(!fx.part().dapPart()->hasClient());
}

} // namespace

// ── ROM code: published sources, documents disassembled on the fly ───────

namespace {

const char* kRomSources = "../../library/debugger/tests/fixtures/rom-sources";


// The PC-1500 in RUN mode with its CE-150 (the bundled startup preset).
Value pc1500(Value::Object more = {}) {
    more.push_back({"preset", Value(fs::absolute(kPc1500Preset).string())});
    return Value(std::move(more));
}

// The code `code` (a call of ROM code, then a return to BASIC) put at
// `at` while stopped at the entry, BASIC's `command` running it into an
// instruction breakpoint there, then one stepIn into the call.
bool intoRom(Client& c, const std::string& code, const char* at, const char* command, Value extra = Value(Value::Object{})) {
    c.begin();
    Value::Object args{{"stopOnEntry", Value(true)}, {"command", Value(command)}};
    if (const auto* m = extra.members())
        for (const auto& kv : *m) args.push_back(kv);
    c.request("attach", Value(std::move(args)));
    c.request("configurationDone");
    if (!c.event("stopped")) return false;
    const Value w = c.request("writeMemory", obj({{"memoryReference", Value(at)}, {"data", Value(calcu::sessions::base64(code))}}));
    if (calcu::sessions::intOf(w, "bytesWritten") != std::int64_t(code.size())) return false;
    c.request("setInstructionBreakpoints", obj({{"breakpoints", Value(Value::Array{obj({{"instructionReference", Value(at)}})})}}));
    c.request("continue", obj({{"threadId", Value(1)}}));
    const auto hit = c.event("stopped", 6000);
    if (!hit || calcu::sessions::textOf(*hit, "reason") != "breakpoint") return false;
    c.request("setInstructionBreakpoints", obj({{"breakpoints", Value(Value::Array{})}}));
    return c.stoppedBy("stepIn") == "step";
}

} // namespace

// Without a source of the ROM: frame 0 gets a document disassembled on the
// fly, so VS Code stays on it; a breakpoint in it holds.
TEST(step_into_rom_shows_a_document_made_on_the_fly) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    CHECK(intoRom(c, "\xBE\xC0\x0E\x9A", "0x40C5", "CALL &40C5", pc1500()));   // SJP C00E, RTN
    const Top t = c.top();
    const std::int64_t ref = calcu::sessions::intOf(t.source, "sourceReference", 0);
    CHECK(ref > 0);
    CHECK_EQ(calcu::sessions::textOf(t.source, "name"), std::string("C00E.asm"));
    const std::string text = calcu::sessions::textOf(c.request("source", obj({{"source", t.source}})), "content");
    CHECK(lineOf(text, t.line).find("; C00E  A57A07") != std::string::npos);
    // A breakpoint on the document's next instruction, hit.
    const Value bps = c.request("setBreakpoints", obj({{"source", t.source},
                                                        {"breakpoints", Value(Value::Array{obj({{"line", Value(t.line + 1)}})})}}));
    const Value* list = bps.find("breakpoints");
    CHECK(list && list->elements() && calcu::sessions::boolOf(list->elements()->front(), "verified"));
    CHECK_EQ(c.stoppedBy("continue"), std::string("breakpoint"));
    const Top next = c.top();
    CHECK_EQ(calcu::sessions::intOf(next.source, "sourceReference", 0), ref);
    CHECK_EQ(next.line, t.line + 1);
}

// With `romSources` naming a clone's folder: frame 0 is the published
// source's line, on the PC-1500's LH5801 and on the PC-1600's Z-80 (bank 0).
TEST(step_into_rom_shows_its_published_source) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    const std::string folder = fs::absolute(kRomSources).lexically_normal().string();
    {
        SessionFixture fx;
        CHECK(started(fx));
        Client c(fx);
        CHECK(intoRom(c, "\xBE\xC0\x0E\x9A", "0x40C5", "CALL &40C5", pc1500({{"romSources", Value(Value::Array{Value(folder)})}})));
        CHECK(!c.said("ROM source "));   // a source taken is not told
        const Top t = c.top();
        CHECK_EQ(calcu::sessions::textOf(t.source, "path"), folder + "/pc1500/PC-1500-A04.asm");
        CHECK_EQ(t.line, 47);   // lda (0x7A07)  ; C00E  a57a07
    }
    {
        SessionFixture fx;
        CHECK(started(fx, "PC-1600"));
        Client c(fx);
        CHECK(intoRom(c, std::string("\xCD\x0B\x00\xC9", 4), "0xC100", "CALL &C100", obj({{"romSources", Value(folder)}})));
        const Top t = c.top();
        CHECK_EQ(calcu::sessions::textOf(t.source, "path"), folder + "/pc1600/PC1600-P0-B0.asm");
        CHECK_EQ(t.line, 19);   // ld de, (CRSRY)  ; 000B  ed5b5ff0
    }
}

// Page B's bank 3 is two ROM halves: their sources bind as banks 3a and
// 3b, a breakpoint in 3b's holds only while 3b is in, and a listing with a
// plain bank 3 there is told, not bound.
TEST(page_b_rom_halves_are_banks_3a_and_3b) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    const std::string folder = fs::absolute(kRomSources).lexically_normal().string();
    const std::string pageB = fs::absolute("tests/fixtures/cuasm/page-b.dbg.json").string();
    SessionFixture fx;
    CHECK(started(fx, "PC-1600"));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"romSources", Value(folder)},
                             {"listings", Value(Value::Array{obj({{"path", Value(pageB)}, {"cpu", Value("z80")}, {"bank", Value(3)}})})}}));
    CHECK(c.said("page-b.dbg.json: Page B (4000-7FFF) has no plain bank 3"));
    const auto messageAt = [&](const char* file, int line) {
        const Value bps = c.request("setBreakpoints", obj({{"source", obj({{"path", Value(folder + "/pc1600/" + file)}})},
                                                            {"breakpoints", Value(Value::Array{obj({{"line", Value(line)}})})}}));
        const Value* list = bps.find("breakpoints");
        return list && list->elements() && !list->elements()->empty()
                   ? calcu::sessions::textOf(list->elements()->front(), "message") : std::string("no breakpoint");
    };
    CHECK_EQ(messageAt("PC1600-P1-B3.asm", 14), std::string("Only while bank 3a"));
    CHECK_EQ(messageAt("PC1600-P1-B3B.asm", 14), std::string("Only while bank 3b"));
}

TEST(bank_key_takes_3a_and_3b) {
    const auto& keys = debug::attach::kTables;
    std::string error;
    const Value item3b = obj({{"path", Value("a.dbg.json")}, {"bank", Value("3b")}});
    CHECK(calcu::dap::checkAttach(item3b, keys.listing, keys, &error));
    CHECK(calcu::dap::checkAttach(obj({{"path", Value("a.dbg.json")}, {"bank", Value(3)}}), keys.listing, keys, &error));
    CHECK(!calcu::dap::checkAttach(obj({{"path", Value("a.dbg.json")}, {"bank", Value(8)}}), keys.listing, keys, &error));
    CHECK_EQ(error, std::string("Bad \"bank\": one of 0, 1, 2, 3, 3a, 3b, 4, 5, 6, 7"));
    const calcu::debugger::Qualifier q = calcu::dap::qualifierOf(item3b, keys.listing);
    CHECK(q.fields.size() == 1 && q.fields[0].value == "3b" && q.describe() == "bank 3b");
    CHECK_EQ(calcu::dap::qualifierOf(obj({{"bank", Value(6)}}), keys.listing).describe(), std::string("bank 6"));
}

TEST(rom_sources_key_checked) {
    const auto& keys = debug::attach::kTables;
    std::string error;
    CHECK(calcu::dap::checkAttach(obj({{"romSources", Value("~/PC-1600-ROM")}}), keys.block, keys, &error));
    CHECK(calcu::dap::checkAttach(obj({{"romSources", Value(Value::Array{Value("a"), Value("b")})}}), keys.block, keys, &error));
    CHECK(!calcu::dap::checkAttach(obj({{"romSources", Value(3)}}), keys.block, keys, &error));
    CHECK_EQ(error, std::string("Bad \"romSources\": a folder or a list of folders"));
}

// ── The Debug Console's mini-assembler (docs/DAP.md, Debug Console commands) ──

namespace {

// A line of the Debug Console (`evaluate`, context `repl`) on `frameId`.
std::optional<Value> repl(Client& c, const std::string& line, int frameId = 1000) {
    return c.response(c.send("evaluate", obj({{"expression", Value(line)}, {"context", Value("repl")}, {"frameId", Value(frameId)}})));
}
std::string replResult(Client& c, const std::string& line, int frameId = 1000) {
    const auto r = repl(c, line, frameId);
    if (!r || !calcu::sessions::boolOf(*r, "success")) {
        std::fprintf(stderr, "  %s: %s\n", line.c_str(), r ? calcu::sessions::textOf(*r, "message").c_str() : "no response");
        return {};
    }
    const Value* b = r->find("body");
    return b ? calcu::sessions::textOf(*b, "result") : std::string();
}
std::string replRefusal(Client& c, const std::string& line, int frameId = 1000) {
    const auto r = repl(c, line, frameId);
    if (!r) return "(no response)";
    return calcu::sessions::boolOf(*r, "success") ? std::string() : calcu::sessions::textOf(*r, "message");
}
std::string byteAt(Client& c, const std::string& addr, int frameId = 1000) {
    return calcu::sessions::textOf(
        c.request("evaluate", obj({{"expression", Value("[" + addr + "]")}, {"context", Value("watch")}, {"frameId", Value(frameId)}})),
        "result");
}
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

bool stoppedOnEntry(Client& c) {
    c.begin();
    c.request("attach", obj({{"stopOnEntry", Value(true)}}));
    c.request("configurationDone");
    return !c.stopReason().empty();
}

} // namespace

// The CPU is the frame's thread's: on the PC-1600 the Z-80 (thread 1) and
// the LH5803 (thread 2, whose ME0 0000-7FFF is the Z-80's 8000-FFFF);
// cpu=z80u takes the Z-80's undocumented instructions, another CPU's name
// is refused.
TEST(asm_cpu_per_thread_on_the_pc1600) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx, "PC-1600"));
    Client c(fx);
    CHECK(stoppedOnEntry(c));
    CHECK(has(replResult(c, "asm 0xC100 ld a, 5; ret"), "C100  3E 05"));
    CHECK(byteAt(c, "0xC102").rfind("0xC9", 0) == 0);
    CHECK(has(replRefusal(c, "asm 0xC110 sll a"), "Not assembled"));
    CHECK(c.said("cpu z80u"));   // cuasm's diagnostic, as it prints it
    CHECK(has(replResult(c, "asm 0xC110 cpu=z80u sll a"), "C110  CB 37"));
    CHECK(has(replRefusal(c, "asm 0xC110 cpu=lh5803 nop"), "not the CPU of this thread"));
    // The LH5803's thread: its instructions, its addresses.
    CHECK(has(replResult(c, "asm 0x4120 nop; nop", 2000), "4120  38"));
    CHECK(byteAt(c, "0xC121").rfind("0x38", 0) == 0);
    const auto mem = c.event("memory");
    CHECK(mem.has_value());
    CHECK(has(replRefusal(c, "asm 0x4130 ld a, 5", 2000), "Not assembled"));
}

// ADDR's qualifiers go on the write: a page bank of the Z-80 (page D's
// bank 0 is the internal RAM; page B's bank 3a is ROM, refused with nothing
// written; a plain 3 there is no bank), PU/PV on the PC-1500's LH5801.
TEST(asm_qualifiers_go_on_the_write) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    {
        SessionFixture fx;
        CHECK(started(fx, "PC-1600"));
        Client c(fx);
        CHECK(stoppedOnEntry(c));
        CHECK(has(replResult(c, "asm 0xC120 bank=0 ld a, 7"), "C120  3E 07"));
        CHECK(byteAt(c, "0xC121").rfind("0x07", 0) == 0);
        const std::string rom = byteAt(c, "0x4010");
        CHECK(has(replRefusal(c, "asm 0x4010 bank=3a nop"), "4010 (bank 3a) can't be written"));
        CHECK(has(replRefusal(c, "asm 0x4010 bank=3 nop"), "no plain bank 3"));
        CHECK_EQ(byteAt(c, "0x4010"), rom);
        CHECK(has(replRefusal(c, "asm 0xC120 pv=1 nop"), "no qualifier of SC7852"));
    }
    {
        SessionFixture fx;
        CHECK(started(fx, "PC-1500A"));
        Client c(fx);
        CHECK(stoppedOnEntry(c));
        CHECK(has(replResult(c, "asm 0x7C00 pu=1 pv=0 nop"), "7C00  38"));
        CHECK(byteAt(c, "0x7C00").rfind("0x38", 0) == 0);
        CHECK(has(replRefusal(c, "asm 0x7C00 bank=3 nop"), "no qualifier of LH5801"));
        CHECK(has(replRefusal(c, "asm 0xF000 me=1 nop"), "F000 (me1) is I/O"));   // ME1: never written by asm
    }
}
