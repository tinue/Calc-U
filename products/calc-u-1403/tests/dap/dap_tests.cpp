// The DAP server (library/dap/) on Calc-U-1403 (app/DapProduct1403): the
// part (its port, a second client) and the session (the attach keys,
// Build & Load of an sc61 program with its listing, line breakpoints,
// stepping over and out of a CALL, a ROM bank's listing bound to its bank,
// the display, the model) -- driven through a test transport (bytes in and
// out, on the test's thread) in the app session as a GUI hosts it
// (app/AppPart1403), one host call at a time on the test's wall time. The
// scenarios of tools/dap_smoke.py --product c1403 run against the harness
// and the Qt app (CalcU1403DapSmoke, …SmokeQt). A program of its own
// (CalcU1403DapTests), so that CalcU1403Tests' budget stays as it is.
// The programs are those of tests/fixtures/sc61/ (README.md there).

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../Test1403.hpp"
#include "AppPart1403.hpp"
#include "AttachKeys1403.hpp"
#include "DapProduct1403.hpp"
#include "Product1403.hpp"
#include "Pump.hpp"
#include "TestFrontend.hpp"
#include "TestHarness.hpp"
#include "dap/DapConfig.hpp"
#include "dap/DapJson.hpp"
#include "dap/DapPart.hpp"
#include "dap/DapWire.hpp"
#include "debugger/DebuggerPart.hpp"
#include "debugger/RunControl.hpp"
#include "machine/DebugTarget.hpp"
#include "sessions/LibraryTopics.hpp"

namespace {

namespace fs = std::filesystem;
namespace sessions = calcu::sessions;
using calcu::dap::Value;
using c1403::test::kNoRoms;
using c1403::test::romsPresent;

const std::string kDir = "tests/fixtures/sc61/";
std::string path(const std::string& name) { return fs::absolute(kDir + name).string(); }

// The app session as a GUI hosts it, on the test's wall time: each read of
// the clock takes 100 us (the host's work inside a call), so an operation
// at full speed sees its allowance pass.
struct Fixture {
    calcu::settings::SettingsFile settings = calcu::settings::SettingsFile::defaultsOnly(c1403::settingsDecl());
    std::unique_ptr<calcu::settings::Paths> paths;
    calcu::pacing::WallTime now{std::chrono::hours(1)};
    sessions::test::TestFrontend fe;
    sessions::ProductSession<c1403::AppPart1403> app;
    sessions::ListenerId me = 0;

    Fixture() {
        calcu::settings::HostDirs dirs;
        dirs.frontend = calcu::settings::FrontendKind::Given;
        paths = std::make_unique<calcu::settings::Paths>(settings, dirs);
        c1403::AppSetup1403 s;
        s.roms = c1403::test::roms();
        s.settings = &settings;
        s.paths = paths.get();
        calcu::shell::HostSessionSetup host;
        host.clock = [this] { return now += std::chrono::microseconds(100); };
        host.jitterSeed = 1403u;
        app = c1403::make1403Session(std::move(s), std::move(host));
        me = session().listen(fe, sessions::HostServices{});
    }
    ~Fixture() {
        if (app.session) session().close();
    }
    sessions::AppSession& session() { return *app.session; }
    calcu::parts::LibraryParts& lib() { return app.part->libraryParts(); }
    calcu::machine::Machine* machine() { return session().machineSession().machine(); }
    void call() { calcu::testing::pumpFrame(session(), now); }
    void runFor(double seconds) {
        calcu::testing::pumpFor(session(), now, std::chrono::microseconds(static_cast<std::int64_t>(seconds * 1e6)));
    }
    bool started() {
        const auto id = session().send(me, sessions::Command{sessions::kStartCommand, Value::object({})});
        calcu::testing::pumpUntil(session(), now, [&] { return fe.reply(id) && machine() && !session().context().busy(); },
                                  std::chrono::seconds(60));
        return machine() != nullptr;
    }
    // The SC61860 target's qualifier now: the bank latched at 3C00.
    std::vector<std::string> bankNow() {
        calcu::machine::Debugging* d = machine() ? machine()->debugging() : nullptr;
        return d ? d->target(0).qualifierNow() : std::vector<std::string>{};
    }
};

struct TestTransport final : calcu::dap::DapTransport {
    std::optional<std::uint16_t> listening;
    std::string busy, out;
    int dropped = 0, quits = 0;
    std::optional<std::string> listen(std::uint16_t port, std::string b) override {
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
    Fixture& fx;
    calcu::dap::DapPart& part;
    TestTransport t;
    calcu::dap::DapReader reader;
    std::int64_t seq = 1;
    std::vector<Value> events;
    std::map<std::int64_t, Value> responses;
    std::vector<std::string> output;

    explicit Client(Fixture& f) : fx(f), part(*f.lib().dap()) {
        part.setTransport(&t);
        part.setRunPort(c1403::kDefaultDapPort);
    }
    ~Client() { part.setTransport(nullptr); }
    void connect() { part.take(calcu::dap::DapInput{calcu::dap::DapInput::Kind::Connected, {}}); }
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
    Value request(const std::string& command, Value args = Value(Value::Object{})) {
        const auto r = response(send(command, std::move(args)));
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
        request("initialize", obj({{"adapterID", Value("c1403")}}));
    }
    calcu::debugger::RunControl& rc() { return fx.lib().debugger().runControl(); }
    // The top frame's source line, or -1.
    int line() {
        const Value st = request("stackTrace", obj({{"threadId", Value(1)}, {"startFrame", Value(0)}, {"levels", Value(1)}}));
        const Value* frames = st.find("stackFrames");
        if (!frames || !frames->elements() || frames->elements()->empty()) return -1;
        return static_cast<int>(calcu::dap::intOf(frames->elements()->front(), "line"));
    }
    std::string sourceName() {
        const Value st = request("stackTrace", obj({{"threadId", Value(1)}, {"startFrame", Value(0)}, {"levels", Value(1)}}));
        const Value* frames = st.find("stackFrames");
        if (!frames || !frames->elements() || frames->elements()->empty()) return {};
        const Value* source = frames->elements()->front().find("source");
        return source ? calcu::dap::textOf(*source, "name") : std::string();
    }
    Value breakpoints(const std::string& source, std::vector<int> lines) {
        Value::Array list;
        for (int l : lines) list.push_back(obj({{"line", Value(l)}}));
        return request("setBreakpoints", obj({{"source", obj({{"path", Value(path(source))}})}, {"breakpoints", Value(std::move(list))}}));
    }
};

Value dapdemo(const char* after) {
    return obj({{"bin", Value(path("dapdemo.bin"))}, {"listing", Value(path("dapdemo.lst"))}, {"after", Value(after)}});
}

// Attached with the fixture's preset and dapdemo loaded, stopped at its entry (line 8).
bool atEntry(Client& c, Value extra = Value(Value::Object{})) {
    c.begin();
    Value::Object args{{"preset", Value(path("dap-pc1403h.pc1403h"))}, {"program", dapdemo("stopOnEntry")}};
    if (const auto* m = extra.members())
        for (const auto& kv : *m) args.push_back(kv);
    c.request("attach", Value(std::move(args)));
    c.request("configurationDone");
    const auto stop = c.event("stopped");
    if (!stop || calcu::dap::textOf(*stop, "reason") != "entry") {
        std::fprintf(stderr, "  no stop at the entry (%s):\n", stop ? calcu::dap::textOf(*stop, "reason").c_str() : "none");
        for (const auto& o : c.output) std::fprintf(stderr, "    %s", o.c_str());
        std::fprintf(stderr, "    display: %s\n", calcu::dap::writeJson(c.request("c1403/display-text")).c_str());
        return false;
    }
    return true;
}

} // namespace

// ── The part ─────────────────────────────────────────────────────────────

TEST(dap1403_listens_on_its_own_port_by_setting) {
    Fixture fx;
    calcu::dap::DapPart* part = fx.lib().dap();
    CHECK(part != nullptr);   // in the app layer of a native host
    if (!part) return;
    TestTransport t;
    part->setTransport(&t);
    CHECK(!t.listening);   // dap-enabled is off by default
    fx.settings.set("debug", "dap-enabled", "true");
    fx.call();
    CHECK(t.listening && *t.listening == c1403::kDefaultDapPort);   // 32140, beside Calc-U-1600's 32168
    CHECK_EQ(part->status().status, std::string("Listening on 127.0.0.1:32140"));
    part->setTransport(nullptr);
}

TEST(dap1403_second_client_told_and_closed) {
    Fixture fx;
    Client c(fx);
    calcu::dap::DapReader r;
    r.feed(c.t.busy);
    const auto body = r.next();
    CHECK(body && body->find("Calc-U-1403 already has a debugger attached") != std::string::npos);
}

// ── The attach keys ──────────────────────────────────────────────────────

TEST(dap1403_attach_keys_bank_model_cpu) {
    const auto& keys = c1403::attachKeys1403();
    std::string error;
    using calcu::dap::checkAttach;
    // A ROM bank's listing: 08-0B, as the target writes it.
    CHECK(checkAttach(obj({{"path", Value("a.lst")}, {"bank", Value("0x0a")}}), keys.listing, keys, &error));
    CHECK(!checkAttach(obj({{"path", Value("a.lst")}, {"bank", Value(3)}}), keys.listing, keys, &error));
    CHECK_EQ(error, std::string("Bad \"bank\": a number from &08 to &0B (&, 0x or $ for hex)"));
    const calcu::debugger::Qualifier q = calcu::dap::qualifierOf(obj({{"bank", Value("&0A")}}), keys.listing);
    CHECK_EQ(q.describe(), std::string("bank 0x0a"));
    // A program goes into RAM: no bank; the one CPU.
    CHECK(calcu::debugger::attach::find(keys.program, "bank") == nullptr);
    CHECK(checkAttach(obj({{"bin", Value("a.bin")}, {"cpu", Value("sc61860")}}), keys.program, keys, &error));
    CHECK(!checkAttach(obj({{"bin", Value("a.bin")}, {"cpu", Value("lh5801")}}), keys.program, keys, &error));
    // The models of the catalogue.
    for (const char* model : {"PC-1403H", "PC-1403", "PC-1401", "PC-1402", "PC-1421"})
        CHECK(checkAttach(obj({{"model", Value(model)}}), keys.block, keys, &error));
    CHECK(!checkAttach(obj({{"model", Value("PC-1500")}}), keys.block, keys, &error));
}

// ── Build & Load, breakpoints, stepping ──────────────────────────────────

TEST(dap1403_build_and_load_stops_at_the_entry) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atEntry(c));
    CHECK(c.said("Clean start: preset"));
    CHECK(c.said("Loaded dapdemo.bin at E030-E055; start with CALL &E030"));
    CHECK(!c.said("don't match"));
    CHECK_EQ(c.line(), 8);
    CHECK_EQ(c.sourceName(), std::string("dapdemo.asm"));
    // The registers by name, in any case, in expressions and the Registers scope.
    CHECK(calcu::dap::textOf(c.request("evaluate", obj({{"expression", Value("pc")}})), "result").rfind("0xE030", 0) == 0);
    CHECK(calcu::dap::textOf(c.request("evaluate", obj({{"expression", Value("PC+1")}})), "result").rfind("0xE031", 0) == 0);
    CHECK(c.refusal("setVariable", obj({{"variablesReference", Value(1000 * 4 + 1)}, {"name", Value("A")}, {"value", Value("0x12")}})).empty());
    CHECK(calcu::dap::textOf(c.request("evaluate", obj({{"expression", Value("a")}})), "result").rfind("0x12", 0) == 0);
    const Value regs = c.request("variables", obj({{"variablesReference", Value(1000 * 4 + 1)}}));
    const Value* list = regs.find("variables");
    CHECK(list && list->elements() && !list->elements()->empty() && calcu::dap::textOf(list->elements()->front(), "name") == "A");
    // The defaults: the listing's lowest line with bytes, the load address as entry.
    const Value b = c.request("c1403/load", obj({{"bin", Value(path("dapdemo.bin"))}, {"listing", Value(path("dapdemo.lst"))},
                                                 {"cleanStart", Value(false)}}));
    CHECK_EQ(calcu::dap::textOf(b, "start"), std::string("0xE030"));
    CHECK_EQ(calcu::dap::textOf(b, "end"), std::string("0xE055"));
    CHECK_EQ(calcu::dap::textOf(b, "call"), std::string("CALL &E030"));
    const Value sub = c.request("c1403/load", obj({{"bin", Value(path("dapdemo.bin"))}, {"listing", Value(path("dapdemo.lst"))},
                                                   {"entry", Value("SUB")}, {"cleanStart", Value(false)}}));
    CHECK_EQ(calcu::dap::textOf(sub, "call"), std::string("CALL &E04E"));
    // Without a listing the code needs its address.
    const std::string why = c.refusal("c1403/load", obj({{"bin", Value(path("dapdemo.bin"))}, {"cleanStart", Value(false)}}));
    CHECK(why.find("needs the address") != std::string::npos && why.find("listing") != std::string::npos);
}

TEST(dap1403_line_breakpoint_hit) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atEntry(c));
    const Value bps = c.breakpoints("dapdemo.asm", {22});   // the empty line before SUB: SUB's first
    const Value* list = bps.find("breakpoints");
    CHECK(list && list->elements() && calcu::dap::boolOf(list->elements()->front(), "verified") &&
          calcu::dap::intOf(list->elements()->front(), "line") == 23);
    c.request("continue", obj({{"threadId", Value(1)}}));
    const auto stop = c.event("stopped");
    CHECK(stop && calcu::dap::textOf(*stop, "reason") == "breakpoint");
    CHECK_EQ(c.line(), 23);
}

// Needs the SC61860 target's step over and out (core/Debug/Sc61860Debugging:
// CALL and CAL as calls, RTN as the return).
TEST(dap1403_step_over_a_call_and_out_of_it) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atEntry(c));
    c.request("next", obj({{"threadId", Value(1)}}));
    CHECK(c.event("stopped").has_value());
    CHECK_EQ(c.line(), 9);    // CALL SUB
    c.request("next", obj({{"threadId", Value(1)}}));
    CHECK(c.event("stopped").has_value());
    CHECK_EQ(c.line(), 10);   // over it: SUB ran (A = 7 stored at DATA)
    const Value data = c.request("evaluate", obj({{"expression", Value("[DATA]")}, {"context", Value("watch")}}));
    CHECK(calcu::dap::textOf(data, "result").rfind("0x07", 0) == 0);
    // Into SUB by its breakpoint, then out of it: back after the CALL.
    c.breakpoints("dapdemo.asm", {24});
    c.request("c1403/load", dapdemo("stopOnEntry"));
    CHECK(c.event("stopped").has_value());
    c.request("continue", obj({{"threadId", Value(1)}}));
    CHECK(c.event("stopped").has_value());
    CHECK_EQ(c.line(), 24);
    c.breakpoints("dapdemo.asm", {});
    c.request("stepOut", obj({{"threadId", Value(1)}}));
    const auto out = c.event("stopped");
    CHECK(out && calcu::dap::textOf(*out, "reason") == "step");
    CHECK_EQ(c.line(), 10);
}

// The listing of a ROM bank binds to its bank: the breakpoint at 5D97 holds
// only while bank 0A is in, so the call with bank 0B passes it.
TEST(dap1403_rom_bank_listing_breakpoint_only_while_its_bank) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    const Value listings(Value::Array{obj({{"path", Value(path("rom0a.lst"))}, {"bank", Value("0x0a")}})});
    CHECK(atEntry(c, obj({{"listings", listings}})));
    CHECK(!c.said("don't match"));   // bank 0A's bytes at 5D97, read without switching
    const Value bps = c.breakpoints("rom0a.asm", {8});
    const Value* list = bps.find("breakpoints");
    CHECK(list && list->elements() && calcu::dap::boolOf(list->elements()->front(), "verified"));
    CHECK(list && list->elements() && calcu::dap::textOf(list->elements()->front(), "message") == "Only while bank 0x0a");
    c.request("continue", obj({{"threadId", Value(1)}}));
    const auto stop = c.event("stopped");
    CHECK(stop && calcu::dap::textOf(*stop, "reason") == "breakpoint");
    CHECK_EQ(c.sourceName(), std::string("rom0a.asm"));
    CHECK((fx.bankNow() == std::vector<std::string>{"0x0a"}));   // the second call, not the first
    c.request("continue", obj({{"threadId", Value(1)}}));
    fx.runFor(1);
    CHECK_EQ(c.count("stopped"), 0);   // no other stop: the program returned to BASIC
}

// ── The server's own requests, the model ─────────────────────────────────

TEST(dap1403_display_text_reset_quit) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    c.connect();
    fx.runFor(0.5);
    // Without a DAP session: the keys and value forms of the harness's `display-text`.
    const Value text = c.request("c1403/display-text");
    const Value* rows = text.find("rows");
    CHECK(rows && rows->elements() && !rows->elements()->empty());
    CHECK(calcu::dap::isArray(text.find("indicators")));
    CHECK(calcu::dap::intOf(text, "notText", -1) >= 0);
    c.request("initialize");
    c.request("attach", obj({{"preset", Value(path("dap-pc1403h.pc1403h"))}}));
    c.request("configurationDone");
    fx.runFor(0.5);
    const Value ready = c.request("c1403/display-text");
    const Value* lines = ready.find("rows");
    CHECK(lines && lines->elements() && !lines->elements()->empty() &&
          calcu::dap::textOf(Value::object({{"x", lines->elements()->front()}}), "x").find('>') != std::string::npos);
    c.request("c1403/reset", obj({{"kind", Value("allReset")}}));
    const auto stop = c.event("stopped");
    CHECK(stop && calcu::dap::textOf(*stop, "reason") == "entry" && c.rc().paused());
    c.request("c1403/quit");
    CHECK_EQ(c.t.quits, 1);
    CHECK(!fx.lib().dap()->hasClient());
}

TEST(dap1403_model_without_a_preset) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    CHECK_EQ(fx.machine()->model().value, std::string("PC-1403H"));
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"model", Value("PC-1403")}}));
    CHECK(fx.machine() && fx.machine()->model().value == "PC-1403");
    c.request("configurationDone");
    // Build & Load's clean start keeps the configuration's model.
    c.request("c1403/load", obj({{"bin", Value(path("data.bin"))}, {"listing", Value(path("data.lst"))}, {"after", Value("none")}}));
    CHECK(c.said("Clean start: Cold boot"));
    CHECK(fx.machine() && fx.machine()->model().value == "PC-1403");
    CHECK(c.said("Loaded data.bin at E030-E04D; start with CALL &E04B"));   // its ENTRY
}

// ── ROM code: published sources, documents disassembled on the fly ───────

namespace {

// Frame 0 of the stack after a stop: its source object (empty without one),
// line and name.
struct Top {
    Value source = Value(Value::Object{});
    int line = -1;
    std::string name;
};
Top top(Client& c) {
    Top t;
    const Value st = c.request("stackTrace", obj({{"threadId", Value(1)}, {"startFrame", Value(0)}, {"levels", Value(2)}}));
    const Value* frames = st.find("stackFrames");
    if (!frames || !frames->elements() || frames->elements()->empty()) return t;
    const Value& f = frames->elements()->front();
    if (const Value* s = f.find("source")) t.source = *s;
    t.line = static_cast<int>(calcu::dap::intOf(f, "line", -1));
    t.name = calcu::dap::textOf(f, "name");
    return t;
}

// The line `n` (from 1) of a document's text.
std::string lineOf(const std::string& text, int n) {
    std::size_t at = 0;
    for (int i = 1; i < n; ++i) {
        const std::size_t nl = text.find('\n', at);
        if (nl == std::string::npos) return {};
        at = nl + 1;
    }
    return text.substr(at, text.find('\n', at) - at);
}

// Stopped on dapdemo's first CALL $5D97 (bank 0B in), then one stepIn into it.
bool intoRom(Client& c, Value extra = Value(Value::Object{})) {
    if (!atEntry(c, std::move(extra))) return false;
    c.breakpoints("dapdemo.asm", {13});
    c.request("continue", obj({{"threadId", Value(1)}}));
    const auto hit = c.event("stopped");
    if (!hit || c.line() != 13) return false;
    c.breakpoints("dapdemo.asm", {});
    c.request("stepIn", obj({{"threadId", Value(1)}}));
    const auto step = c.event("stopped");
    return step && calcu::dap::textOf(*step, "reason") == "step";
}

} // namespace

// Without a source of the ROM: frame 0 gets a document disassembled on the
// fly (so VS Code stays on it), the CALL is history; a breakpoint set in
// the document holds only while its bank is in.
TEST(dap1403_step_into_rom_shows_a_document_made_on_the_fly) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(intoRom(c));
    const Top t = top(c);
    const std::int64_t ref = calcu::dap::intOf(t.source, "sourceReference", 0);
    CHECK(ref > 0);
    CHECK(!t.source.find("path"));
    CHECK_EQ(calcu::dap::textOf(t.source, "name"), std::string("5D97 (bank 0x0b).asm"));
    CHECK(t.name.rfind("5D97", 0) == 0);
    const Value doc = c.request("source", obj({{"source", t.source}, {"sourceReference", Value(ref)}}));
    const std::string text = calcu::dap::textOf(doc, "content");
    CHECK(lineOf(text, t.line).find("; 5D97  37") != std::string::npos);
    CHECK(lineOf(text, t.line).find("RTN") != std::string::npos);
    CHECK(c.refusal("source", obj({{"sourceReference", Value(9999)}})).find("No source") != std::string::npos);
    // The history keeps the CALL at its line of dapdemo.asm, subtle.
    const Value st = c.request("stackTrace", obj({{"threadId", Value(1)}, {"startFrame", Value(1)}, {"levels", Value(1)}}));
    const Value* frames = st.find("stackFrames");
    CHECK(frames && frames->elements() && !frames->elements()->empty());
    if (frames && frames->elements() && !frames->elements()->empty()) {
        const Value& call = frames->elements()->front();
        CHECK_EQ(calcu::dap::textOf(call, "presentationHint"), std::string("subtle"));
        CHECK_EQ(calcu::dap::intOf(call, "line"), std::int64_t(13));
    }
    // A breakpoint in the document: only while bank 0B is in.
    const Value bps = c.request("setBreakpoints", obj({{"source", t.source},
                                                        {"breakpoints", Value(Value::Array{obj({{"line", Value(t.line)}})})}}));
    const Value* list = bps.find("breakpoints");
    CHECK(list && list->elements() && calcu::dap::boolOf(list->elements()->front(), "verified"));
    CHECK(list && list->elements() && calcu::dap::textOf(list->elements()->front(), "message") == "Only while bank 0x0b");
    c.request("c1403/load", dapdemo("stopOnEntry"));
    CHECK(c.event("stopped").has_value());
    c.request("continue", obj({{"threadId", Value(1)}}));
    const auto hit = c.event("stopped");
    CHECK(hit && calcu::dap::textOf(*hit, "reason") == "breakpoint");
    const Top again = top(c);
    CHECK_EQ(calcu::dap::intOf(again.source, "sourceReference", 0), ref);   // the same document
    CHECK_EQ(again.line, t.line);
    c.request("continue", obj({{"threadId", Value(1)}}));
    fx.runFor(1);
    CHECK_EQ(c.count("stopped"), 0);   // bank 0A's 5D97 passes it
}

// With `romSources` naming a folder with the bank's published source: frame
// 0 is its line.
TEST(dap1403_step_into_rom_shows_its_published_source) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    const std::string folder = fs::absolute("tests/fixtures/rom-sources").string();
    CHECK(intoRom(c, obj({{"romSources", Value(folder)}})));
    CHECK(c.said("ROM source PC1403-BANK0B.asm (SC61860, bank 0x0b)"));
    const Top t = top(c);
    CHECK_EQ(calcu::dap::textOf(t.source, "path"),
             fs::absolute("tests/fixtures/rom-sources/PC1403-BANK0B.asm").lexically_normal().string());
    CHECK_EQ(t.line, 22);   // RTN  ; 5D97  37
    // Its labels name the code.
    const Value dis = c.request("disassemble", obj({{"memoryReference", Value("0x5D95")}, {"instructionCount", Value(1)}}));
    const Value* ins = dis.find("instructions");
    CHECK(ins && ins->elements() && calcu::dap::textOf(ins->elements()->front(), "symbol") == "L5D95");
}

// No published source for the PC-1401: a document made on the fly.
TEST(dap1403_pc1401_rom_stop_has_a_source) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"model", Value("PC-1401")}, {"stopOnEntry", Value(true)}}));
    c.request("configurationDone");
    CHECK(c.event("stopped").has_value());
    c.request("stepIn", obj({{"threadId", Value(1)}}));
    CHECK(c.event("stopped").has_value());
    const Top t = top(c);
    CHECK(calcu::dap::intOf(t.source, "sourceReference", 0) > 0);
    CHECK(t.line > 0);
}

// A jump the ROM builds in RAM (the far call's JP 40jj at FF8C, followed by
// its bank stack): the document made there ends after the JP.
TEST(dap1403_document_ends_after_a_jump) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atEntry(c));
    CHECK(c.refusal("setVariable", obj({{"variablesReference", Value(1000 * 4 + 1)}, {"name", Value("PC")},
                                         {"value", Value("0xFF8C")}}))
              .empty());
    const Top t = top(c);
    const std::int64_t ref = calcu::dap::intOf(t.source, "sourceReference", 0);
    CHECK(ref > 0);
    const std::string text =
        calcu::dap::textOf(c.request("source", obj({{"source", t.source}, {"sourceReference", Value(ref)}})), "content");
    CHECK(lineOf(text, t.line).find("JP") != std::string::npos);
    CHECK(lineOf(text, t.line).find("; FF8C  7940") != std::string::npos);
    CHECK(lineOf(text, t.line + 1).empty());   // nothing after the JP
    CHECK(text.find("FF8C-FF8E") != std::string::npos);
}

// Steps through the ROM's bank switching: farcall's CALL &1D46 (a far call
// of B08:LINE_CLEAR, 5A4E). A step in stops in the routine, a step out right
// after the CALL; asked to be verbose, the step in stops at the stub.
namespace {
bool atFarCall(Client& c) {
    c.begin();
    c.request("attach", obj({{"preset", Value(path("dap-pc1403h.pc1403h"))},
                             {"program", obj({{"bin", Value(path("farcall.bin"))},
                                              {"listing", Value(path("farcall.lst"))},
                                              {"after", Value("stopOnEntry")}})}}));
    c.request("configurationDone");
    const auto stop = c.event("stopped");
    return stop && calcu::dap::textOf(*stop, "reason") == "entry" && top(c).line == 8;
}
bool stepped(Client& c, const char* command, Value::Object args = {}) {
    args.push_back({"threadId", Value(1)});
    c.request(command, Value(std::move(args)));
    const auto stop = c.event("stopped");
    return stop && calcu::dap::textOf(*stop, "reason") == "step";
}
} // namespace

TEST(dap1403_step_in_and_out_pass_the_bank_switching) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atFarCall(c));
    CHECK(stepped(c, "stepIn"));
    CHECK(top(c).name.rfind("5A4E", 0) == 0);   // B08:LINE_CLEAR, the stub and the switch run
    CHECK(stepped(c, "stepOut"));
    const Top back = top(c);
    CHECK_EQ(back.line, 9);   // the RTN after the CALL: the way back runs too
    CHECK(calcu::dap::textOf(back.source, "path").find("farcall") != std::string::npos);
}

TEST(dap1403_verbose_step_in_stops_at_the_stub) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atFarCall(c));
    CHECK(stepped(c, "stepIn", {{"verbose", Value(true)}}));
    CHECK(top(c).name.rfind("1D46", 0) == 0);   // FAR_LINE_CLEAR
    // Inside the switching a step is plain: one line, the stub's next.
    CHECK(stepped(c, "stepIn"));
    CHECK(top(c).name.rfind("1D48", 0) == 0);   // FARCALL_08
}
