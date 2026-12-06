// The DAP server (library/dap/) on Calc-U-1600 -- the part (listening,
// status, held messages, ending) and the session (set-up, Build & Load, requests, events) -- driven through a test
// transport (bytes in and out, on the test's thread) in a session of
// app/tests/SessionFixture.hpp, one host call at a time. The ten scenarios of
// tools/dap_smoke.py --product c1600 run against the harness as CalcU1600DapSmoke.
// A program of its own (CalcU1600DapTests), so that CalcU1600CoreTests' Frequent budget
// stays as it is.

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "SessionFixture.hpp"
#include "TestHarness.hpp"
#include "Debug/AttachKeys.hpp"
#include "dap/DapConfig.hpp"
#include "dap/DapJson.hpp"
#include "dap/DapPart.hpp"
#include "dap/DapSession.hpp"
#include "dap/DapWire.hpp"
#include "debugger/DebuggerPart.hpp"
#include "debugger/RunControl.hpp"
#include "startup/StartupPart.hpp"

namespace {

namespace fs = std::filesystem;
namespace sessions = calcu::sessions;
using sessionfixture::SessionFixture;
using calcu::dap::Value;

const char* kMemtestBin = "tests/fixtures/listings/sdas-lh5801/memtest_stock.bin";
const char* kMemtestRst = "tests/fixtures/listings/sdas-lh5801/memtest.rst";
const char* kMemtestAsm = "tests/fixtures/listings/sdas-lh5801/memtest.asm";
const char* kPc1500Preset = "examples/startup/default-pc1500.pc1500";

struct TestTransport final : calcu::dap::DapTransport {
    std::optional<std::uint16_t> listening;
    std::optional<std::string> refuse;   // listen() fails with it
    std::string busy, out;
    int dropped = 0, quits = 0;
    std::optional<std::string> listen(std::uint16_t port, std::string b) override {
        if (refuse) return refuse;
        listening = port;
        busy = std::move(b);
        return std::nullopt;
    }
    void close() override { listening.reset(); }
    void send(std::string bytes) override { out += bytes; }
    void dropClient() override { ++dropped; }
    void quitProgram() override { ++quits; }
};

Value obj(std::initializer_list<Value::Member> m) { return Value::object(m); }

// A DAP client over the test transport, as VS Code is one over a socket.
struct Client {
    SessionFixture& fx;
    calcu::dap::DapPart& part;
    TestTransport t;
    calcu::dap::DapReader reader;
    std::int64_t seq = 1;
    std::vector<Value> events;
    std::map<std::int64_t, Value> responses;
    std::vector<std::string> output;   // the `output` events' text

    explicit Client(SessionFixture& f) : fx(f), part(*f.part().dapPart()) {
        part.setTransport(&t);
        part.setRunPort(32168);
    }
    ~Client() { part.setTransport(nullptr); }
    void connect() { part.take(calcu::dap::DapInput{calcu::dap::DapInput::Kind::Connected, {}}); }
    void gone() { part.take(calcu::dap::DapInput{calcu::dap::DapInput::Kind::Disconnected, {}}); }
    std::int64_t send(const std::string& command, Value args = Value(Value::Object{})) {
        const std::int64_t s = seq++;
        const Value msg = obj({{"seq", Value(s)}, {"type", Value("request")}, {"command", Value(command)}, {"arguments", args}});
        part.take(calcu::dap::DapInput{calcu::dap::DapInput::Kind::Bytes, calcu::dap::frame(calcu::dap::writeJson(msg))});
        return s;
    }
    void pump() {
        reader.feed(t.out);
        t.out.clear();
        while (auto body = reader.next()) {
            auto v = calcu::dap::parseJson(*body);
            if (!v) continue;
            if (calcu::dap::textOf(*v, "type") == "response") {
                responses[calcu::dap::intOf(*v, "request_seq")] = *v;
            } else {
                if (calcu::dap::textOf(*v, "event") == "output")
                    if (const Value* b = v->find("body")) output.push_back(calcu::dap::textOf(*b, "output"));
                events.push_back(*v);
            }
        }
    }
    // The response to `s`, waited for over at most `calls` host calls.
    std::optional<Value> response(std::int64_t s, int calls = 3000) {
        for (int i = 0;; ++i) {
            pump();
            auto it = responses.find(s);
            if (it != responses.end()) {
                Value r = it->second;
                responses.erase(it);
                return r;
            }
            if (i >= calls) return std::nullopt;
            fx.call();
        }
    }
    // The body of a request that succeeded (an empty object otherwise, with a line).
    Value request(const std::string& command, Value args = Value(Value::Object{}), int calls = 3000) {
        const auto r = response(send(command, std::move(args)), calls);
        if (!r || !calcu::dap::boolOf(*r, "success")) {
            std::fprintf(stderr, "  %s: %s\n", command.c_str(), r ? calcu::dap::textOf(*r, "message").c_str() : "no response");
            return Value(Value::Object{});
        }
        const Value* b = r->find("body");
        return b ? *b : Value(Value::Object{});
    }
    std::string refusal(const std::string& command, Value args = Value(Value::Object{})) {
        const auto r = response(send(command, std::move(args)));
        if (!r) return "(no response)";
        return calcu::dap::boolOf(*r, "success") ? std::string() : calcu::dap::textOf(*r, "message");
    }
    std::optional<Value> event(const std::string& name, int calls = 1200) {
        for (int i = 0;; ++i) {
            pump();
            for (auto it = events.begin(); it != events.end(); ++it)
                if (calcu::dap::textOf(*it, "event") == name) {
                    const Value* b = it->find("body");
                    Value body = b ? *b : Value(Value::Object{});
                    events.erase(it);
                    return body;
                }
            if (i >= calls) return std::nullopt;
            fx.call();
        }
    }
    int count(const std::string& name) {
        pump();
        int n = 0;
        for (const Value& e : events) n += calcu::dap::textOf(e, "event") == name;
        return n;
    }
    bool said(const std::string& part_) {
        pump();
        for (const auto& o : output)
            if (o.find(part_) != std::string::npos) return true;
        return false;
    }
    void begin() {
        connect();
        request("initialize", obj({{"adapterID", Value("c1600")}}));
    }
    calcu::debugger::RunControl& rc() { return fx.part().debuggerPart().runControl(); }
};

Value memtestProgram(const char* after) {
    return obj({{"bin", Value(fs::absolute(kMemtestBin).string())},
                {"listing", Value(fs::absolute(kMemtestRst).string())},
                {"address", Value("0x40C5")},
                {"after", Value(after)}});
}

int lineOfTop(Client& c, int thread = 1) {
    const Value st = c.request("stackTrace", obj({{"threadId", Value(thread)}, {"startFrame", Value(0)}, {"levels", Value(1)}}));
    const Value* frames = st.find("stackFrames");
    if (!frames || !frames->elements() || frames->elements()->empty()) return -1;
    return static_cast<int>(calcu::dap::intOf(frames->elements()->front(), "line"));
}

bool started(SessionFixture& fx, const char* model = "PC-1500A") {
    fx.start(model);
    return fx.part().machine() != nullptr;
}

// ── JSON and framing ─────────────────────────────────────────────────────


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

TEST(stop_on_entry_stays_paused_entry) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"stopOnEntry", Value(true)}}));
    c.request("configurationDone");
    const auto stop = c.event("stopped");
    CHECK(stop && calcu::dap::textOf(*stop, "reason") == "entry" && calcu::dap::boolOf(*stop, "allThreadsStopped"));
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
             "  listings:\n    - a.rst\n  romSources: roms\n";
    }
    const Value args = obj({{"project", Value(project.string())},
                            {"command", Value("CALL &4000")},
                            {"program", obj({{"after", Value("none")}})},
                            {"listings", Value(Value::Array{Value("b.rst")})},
                            {"romSources", Value("/b")},
                            {"vscodeKey", Value(1)}});
    Value config;
    std::string error;
    CHECK(calcu::dap::effectiveConfig(args, fx.part().presetsPart().readSetup(), &fx.part().presetBundle(), &config, &error));
    CHECK_EQ(calcu::dap::textOf(config, "preset"), project.string());   // `project` is the preset
    CHECK_EQ(calcu::dap::textOf(config, "command"), std::string("CALL &4000"));   // the client's key wins
    CHECK(calcu::dap::boolOf(config, "stopOnEntry"));
    const Value* program = config.find("program");
    CHECK(program && calcu::dap::textOf(*program, "after") == "none");   // merged key by key
    CHECK(program && calcu::dap::textOf(*program, "address") == "&4000");
    CHECK(program && calcu::dap::textOf(*program, "bin").find("a.bin") != std::string::npos);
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
    CHECK_EQ(calcu::dap::textOf(config, "preset"), std::string("other.pc1500"));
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
    CHECK(c.refusal("attach", obj({{"program", obj({{"listing", Value("x.rst")}})}})).rfind("Bad \"bin\"", 0) == 0);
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
    const std::string rom = fs::absolute("tests/fixtures/listings/sdas-lh5801/busrom").string();
    {
        std::ofstream f(project);
        f << "format-version: 2\nmodel: PC-1500A\nbus-rom:\n  - file: " << rom << ".bin\n    address: 0x8000\n"
          << "debug:\n  command: CALL &8000\n  listings:\n    - " << rom << ".rst\n";
    }
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"project", Value(project.string())}}));
    const Value bps = c.request("setFunctionBreakpoints", obj({{"breakpoints", Value(Value::Array{obj({{"name", Value("BUSHIT")}})})}}));
    const Value* list = bps.find("breakpoints");
    CHECK(list && list->elements() && !list->elements()->empty() && calcu::dap::boolOf(list->elements()->front(), "verified"));
    fx.runFor(0.5);   // the client is slow to send configurationDone
    c.request("configurationDone");
    const auto stop = c.event("stopped");
    CHECK(stop && calcu::dap::textOf(*stop, "reason") == "breakpoint");
}

TEST(reset_stops_at_the_reset_vector_over_when_it_stops) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"reset", Value("allReset")}, {"stopOnEntry", Value(true)}}));   // answered: the reset is over
    c.request("configurationDone");
    const auto stop = c.event("stopped");
    CHECK(stop && calcu::dap::textOf(*stop, "reason") == "entry");
    const Value st = c.request("stackTrace", obj({{"threadId", Value(1)}, {"levels", Value(1)}}));
    const Value* frames = st.find("stackFrames");
    CHECK(frames && frames->elements() &&
          calcu::dap::textOf(frames->elements()->front(), "instructionPointerReference") == "0xE000");
    // Then stepping and breakpoints work normally.
    c.request("stepIn", obj({{"threadId", Value(1)}, {"granularity", Value("instruction")}}));
    CHECK(c.event("stopped").has_value());
}

TEST(listings_bound_to_their_cpu_with_qualifier_told) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    // memtest's listing on a machine that does not hold memtest: bound, and
    // the client told how many lines differ.
    c.request("attach", obj({{"listings", Value(Value::Array{obj({{"path", Value(fs::absolute(kMemtestRst).string())},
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
    CHECK(c.said("Loaded memtest_stock.bin at 40C5-417C; start with CALL &40C5"));
    const std::string asmPath = fs::absolute(kMemtestAsm).string();
    const Value bps = c.request("setBreakpoints", obj({{"source", obj({{"path", Value(asmPath)}})},
                                                        {"breakpoints", Value(Value::Array{obj({{"line", Value(74)}})})}}));
    const Value* list = bps.find("breakpoints");
    CHECK(list && list->elements() && calcu::dap::boolOf(list->elements()->front(), "verified"));
    fx.runFor(1);
    CHECK_EQ(c.count("stopped"), 0);   // nothing runs before configurationDone, so no breakpoint near the entry is missed
    c.request("configurationDone");
    const auto stop = c.event("stopped");
    CHECK(stop && calcu::dap::textOf(*stop, "reason") == "breakpoint");   // the breakpoint at the entry is not missed
    CHECK_EQ(lineOfTop(c), 74);
}

TEST(entry_rules_and_headerless_without_address) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    SessionFixture fx;
    CHECK(started(fx));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"preset", Value(fs::absolute(kPc1500Preset).string())}}));
    const std::string bin = fs::absolute(kMemtestBin).string(), rst = fs::absolute(kMemtestRst).string();
    // No address: the lowest listing line with bytes; the listing's ENTRY.
    Value b = c.request("c1600/load", obj({{"bin", Value(bin)}, {"listing", Value(rst)}, {"cleanStart", Value(false)}}));
    CHECK_EQ(calcu::dap::textOf(b, "start"), std::string("0x40C5"));
    CHECK_EQ(calcu::dap::textOf(b, "entry"), std::string("0x40C5"));
    b = c.request("c1600/load",
                  obj({{"bin", Value(bin)}, {"listing", Value(rst)}, {"entry", Value("MEMTEST")}, {"cleanStart", Value(false)}}));
    CHECK_EQ(calcu::dap::textOf(b, "entry"), std::string("0x40CC"));
    CHECK_EQ(calcu::dap::textOf(b, "call"), std::string("CALL &40CC"));
    b = c.request("c1600/load", obj({{"bin", Value(bin)}, {"entry", Value(0x40D0)}, {"address", Value("&40C5")},
                                         {"cleanStart", Value(false)}}));
    CHECK_EQ(calcu::dap::textOf(b, "entry"), std::string("0x40D0"));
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
    CHECK(c.event("stopped").has_value());
    const auto generation = fx.session().machineSession().generation();
    c.request("c1600/load");   // no program: the set-up again (the preset rebuilds the machine)
    CHECK(fx.session().machineSession().generation() != generation);
    const auto stop = c.event("stopped");   // and then as at configurationDone: stopOnEntry
    CHECK(stop && calcu::dap::textOf(*stop, "reason") == "entry");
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
        CHECK(calcu::dap::intOf(*a, "seq") < calcu::dap::intOf(*t, "seq"));
        CHECK(calcu::dap::intOf(*t, "seq") < calcu::dap::intOf(*e, "seq"));
        CHECK(calcu::dap::boolOf(*t, "success"));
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
    CHECK(c.event("stopped").has_value());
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
        for (const Value& x : *v->elements()) banks = banks || calcu::dap::textOf(x, "name") == "Banks";
    CHECK(banks);
    const Value bankVars = c.request("variables", obj({{"variablesReference", Value(1000 * 4 + 3)}}));
    const Value* bv = bankVars.find("variables");
    CHECK(bv && bv->elements() && bv->elements()->size() == 4);   // the SC7852's four pages
    // writeMemory, readMemory, the memory event.
    c.request("writeMemory", obj({{"memoryReference", Value("0xC100")}, {"data", Value(calcu::dap::base64("\x5A"))}}));
    CHECK(c.event("memory", 0).has_value());
    const Value mem = c.request("readMemory", obj({{"memoryReference", Value("0xC100")}, {"count", Value(1)}}));
    CHECK_EQ(calcu::dap::unbase64(calcu::dap::textOf(mem, "data")), std::string("\x5A"));
    const Value dis = c.request("disassemble", obj({{"memoryReference", Value("0x0000")}, {"instructionCount", Value(4)}}));
    const Value* ins = dis.find("instructions");
    CHECK(ins && ins->elements() && ins->elements()->size() == 4);
    CHECK_EQ(calcu::dap::textOf(c.request("evaluate", obj({{"expression", Value("2+3*4")}})), "result"), std::string("0x0E (14)"));
    // An error names what is wrong.
    CHECK(c.refusal("evaluate", obj({{"expression", Value("nosuch + 1")}})).find("nosuch") != std::string::npos);
    // Only the registers of now can be changed.
    c.request("stepIn", obj({{"threadId", Value(1)}, {"granularity", Value("instruction")}}));
    CHECK(c.event("stopped").has_value());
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
    CHECK(stop && calcu::dap::textOf(*stop, "reason") == "pause");
    fx.runFor(0.2);
    CHECK_EQ(c.count("stopped"), 0);   // once
    const Value st = c.request("stackTrace", obj({{"threadId", Value(1)}, {"levels", Value(1)}}));
    const std::string pc = calcu::dap::textOf(st.find("stackFrames")->elements()->front(), "instructionPointerReference");
    const Value bps = c.request("setInstructionBreakpoints",
                                obj({{"breakpoints", Value(Value::Array{obj({{"instructionReference", Value(pc)}})})}}));
    const std::int64_t id = calcu::dap::intOf(bps.find("breakpoints")->elements()->front(), "id");
    c.request("continue", obj({{"threadId", Value(1)}}));
    const auto hit = c.event("stopped");
    CHECK(hit && calcu::dap::textOf(*hit, "reason") == "breakpoint" && calcu::dap::boolOf(*hit, "allThreadsStopped"));
    const Value* ids = hit ? hit->find("hitBreakpointIds") : nullptr;
    CHECK(ids && ids->elements() && calcu::dap::intOf(Value::object({{"x", ids->elements()->front()}}), "x") == id);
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
    CHECK(rows && rows->elements() && !rows->elements()->empty() && calcu::dap::boolOf(text, "on"));
    CHECK(calcu::dap::isArray(text.find("indicators")));
    CHECK(calcu::dap::intOf(text, "notText", -1) >= 0);
    CHECK(!text.find("poweredOn") && !text.find("unparsed") && !text.find("status"));
    CHECK_EQ(c.refusal("c1600/screen"), std::string("Unsupported request 'c1600/screen'"));   // `c1600/screen` is no request
    c.request("initialize");
    c.request("attach");
    c.request("configurationDone");
    c.request("c1600/reset", obj({{"kind", Value("reset")}}));
    auto stop = c.event("stopped");
    CHECK(stop && calcu::dap::textOf(*stop, "reason") == "entry" && c.rc().paused());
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

// Frame 0 after a stop: its source (empty without one), line and name.
struct Top {
    Value source = Value(Value::Object{});
    int line = -1;
};
Top top(Client& c, int thread = 1) {
    Top t;
    const Value st = c.request("stackTrace", obj({{"threadId", Value(thread)}, {"startFrame", Value(0)}, {"levels", Value(1)}}));
    const Value* frames = st.find("stackFrames");
    if (!frames || !frames->elements() || frames->elements()->empty()) return t;
    const Value& f = frames->elements()->front();
    if (const Value* s = f.find("source")) t.source = *s;
    t.line = static_cast<int>(calcu::dap::intOf(f, "line", -1));
    return t;
}

std::string lineOf(const std::string& text, int n) {
    std::size_t at = 0;
    for (int i = 1; i < n; ++i) {
        const std::size_t nl = text.find('\n', at);
        if (nl == std::string::npos) return {};
        at = nl + 1;
    }
    return text.substr(at, text.find('\n', at) - at);
}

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
    const Value w = c.request("writeMemory", obj({{"memoryReference", Value(at)}, {"data", Value(calcu::dap::base64(code))}}));
    if (calcu::dap::intOf(w, "bytesWritten") != std::int64_t(code.size())) return false;
    c.request("setInstructionBreakpoints", obj({{"breakpoints", Value(Value::Array{obj({{"instructionReference", Value(at)}})})}}));
    c.request("continue", obj({{"threadId", Value(1)}}));
    const auto hit = c.event("stopped", 6000);
    if (!hit || calcu::dap::textOf(*hit, "reason") != "breakpoint") return false;
    c.request("setInstructionBreakpoints", obj({{"breakpoints", Value(Value::Array{})}}));
    c.request("stepIn", obj({{"threadId", Value(1)}}));
    const auto step = c.event("stopped");
    return step && calcu::dap::textOf(*step, "reason") == "step";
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
    const Top t = top(c);
    const std::int64_t ref = calcu::dap::intOf(t.source, "sourceReference", 0);
    CHECK(ref > 0);
    CHECK_EQ(calcu::dap::textOf(t.source, "name"), std::string("C00E.asm"));
    const std::string text = calcu::dap::textOf(c.request("source", obj({{"source", t.source}})), "content");
    CHECK(lineOf(text, t.line).find("; C00E  A57A07") != std::string::npos);
    // A breakpoint on the document's next instruction, hit.
    const Value bps = c.request("setBreakpoints", obj({{"source", t.source},
                                                        {"breakpoints", Value(Value::Array{obj({{"line", Value(t.line + 1)}})})}}));
    const Value* list = bps.find("breakpoints");
    CHECK(list && list->elements() && calcu::dap::boolOf(list->elements()->front(), "verified"));
    c.request("continue", obj({{"threadId", Value(1)}}));
    const auto hit = c.event("stopped");
    CHECK(hit && calcu::dap::textOf(*hit, "reason") == "breakpoint");
    const Top next = top(c);
    CHECK_EQ(calcu::dap::intOf(next.source, "sourceReference", 0), ref);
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
        CHECK(c.said("ROM source PC-1500-A04.asm (LH5801)"));
        const Top t = top(c);
        CHECK_EQ(calcu::dap::textOf(t.source, "path"), folder + "/pc1500/PC-1500-A04.asm");
        CHECK_EQ(t.line, 47);   // lda (0x7A07)  ; C00E  a57a07
    }
    {
        SessionFixture fx;
        CHECK(started(fx, "PC-1600"));
        Client c(fx);
        CHECK(intoRom(c, std::string("\xCD\x0B\x00\xC9", 4), "0xC100", "CALL &C100", obj({{"romSources", Value(folder)}})));
        CHECK(c.said("ROM source PC1600-P0-B0.asm (Z80 (SC7852), bank 0)"));
        const Top t = top(c);
        CHECK_EQ(calcu::dap::textOf(t.source, "path"), folder + "/pc1600/PC1600-P0-B0.asm");
        CHECK_EQ(t.line, 17);   // ld de,(CRSRY)  ; 000B  ed5b5ff0
    }
}

// Page B's bank 3 is two ROM halves: their sources bind as banks 3a and
// 3b, a breakpoint in 3b's holds only while 3b is in, and a listing with a
// plain bank 3 there is told, not bound.
TEST(page_b_rom_halves_are_banks_3a_and_3b) {
    SKIP_UNLESS(sessionfixture::romsPresent(), "no ROM set");
    const std::string folder = fs::absolute(kRomSources).lexically_normal().string();
    const std::string pageB = fs::absolute("tests/fixtures/listings/zasm/page-b.lst").string();
    SessionFixture fx;
    CHECK(started(fx, "PC-1600"));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"romSources", Value(folder)},
                             {"listings", Value(Value::Array{obj({{"path", Value(pageB)}, {"cpu", Value("z80")}, {"bank", Value(3)}})})}}));
    CHECK(c.said("ROM source PC1600-P1-B3.asm (Z80 (SC7852), bank 3a)"));
    CHECK(c.said("ROM source PC1600-P1-B3B.asm (Z80 (SC7852), bank 3b)"));
    CHECK(c.said("page-b.lst: Page B (4000-7FFF) has no plain bank 3"));
    const Value bps = c.request("setBreakpoints", obj({{"source", obj({{"path", Value(folder + "/pc1600/PC1600-P1-B3B.asm")}})},
                                                        {"breakpoints", Value(Value::Array{obj({{"line", Value(12)}})})}}));
    const Value* list = bps.find("breakpoints");
    CHECK(list && list->elements() && !list->elements()->empty());
    if (list && list->elements() && !list->elements()->empty())
        CHECK_EQ(calcu::dap::textOf(list->elements()->front(), "message"), std::string("Only while bank 3b"));
}

TEST(bank_key_takes_3a_and_3b) {
    const auto& keys = debug::attach::kTables;
    std::string error;
    const Value item3b = obj({{"path", Value("a.lst")}, {"bank", Value("3b")}});
    CHECK(calcu::dap::checkAttach(item3b, keys.listing, keys, &error));
    CHECK(calcu::dap::checkAttach(obj({{"path", Value("a.lst")}, {"bank", Value(3)}}), keys.listing, keys, &error));
    CHECK(!calcu::dap::checkAttach(obj({{"path", Value("a.lst")}, {"bank", Value(8)}}), keys.listing, keys, &error));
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
