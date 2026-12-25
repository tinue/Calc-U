// The DAP server (library/dap/) on the SC61860 models (the product's
// app/SharpDapProduct, sc61860/app/DapLoad1403), its client naming itself
// `c1403`: the
// part (its port, a second client) and the session (the attach keys,
// Build & Load of a program with its listing, line breakpoints,
// stepping over and out of a CALL, a ROM bank's listing bound to its bank,
// the display, the model) -- driven through a test transport (bytes in and
// out, on the test's thread) in the app session as a GUI hosts it
// (App1403.hpp), one host call at a time on the test's wall time. The
// scenarios of tools/dap_smoke.py run against the harness
// and the Qt app (CalcU1600DapSmoke, …SmokeQt). A program of its own
// (CalcU1600Sc61860DapTests), so that CalcU1600Sc61860Tests' budget stays as it is.
// The programs are those of tests/fixtures/cuasm/ (README.md there).

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "../App1403.hpp"
#include "../HarnessRun1403.hpp"
#include "AttachKeys1403.hpp"
#include "Product1403.hpp"
#include "app/Families.hpp"
#include "app/HarnessProduct.hpp"
#include "Pump.hpp"
#include "TestFrontend.hpp"
#include "TestHarness.hpp"
#include "dap/DapConfig.hpp"
#include "files/Files.hpp"
#include "sessions/Json.hpp"
#include "testing/Files.hpp"
#include "testing/TempFolder.hpp"
#include "Machine/RamCard.hpp"
#include "dap/DapPart.hpp"
#include "dap/DapWire.hpp"
#include "dap/tests/DapTestClient.hpp"
#include "debugger/DebuggerPart.hpp"
#include "debugger/RunControl.hpp"
#include "machine/DebugTarget.hpp"
#include "presets/Reader.hpp"
#include "sessions/LibraryTopics.hpp"

namespace {

namespace fs = std::filesystem;
namespace sessions = calcu::sessions;
using calcu::dap::Value;
using c1403::test::kNoRoms;
using c1403::test::romsPresent;

const std::string kDir = "sc61860/tests/fixtures/cuasm/";
std::string path(const std::string& name) { return fs::absolute(kDir + name).string(); }

// The app session as a GUI hosts it, on the test's wall time: each read of
// the clock takes 100 us (the host's work inside a call), so an operation
// at full speed sees its allowance pass.
struct Fixture {
    calcu::pacing::WallTime now{std::chrono::hours(1)};
    sessions::test::TestFrontend fe;
    c1403::test::App1403 host{c1403::kPc1403H, true, /*startupPresets=*/false, hostSetup()};
    calcu::settings::SettingsFile& settings = host.settings;
    sessions::ListenerId me = 0;

    Fixture() { me = session().listen(fe, sessions::HostServices{}); }
    calcu::shell::HostSessionSetup hostSetup() {
        calcu::shell::HostSessionSetup h;
        h.clock = [this] { return now += std::chrono::microseconds(100); };
        h.jitterSeed = 1403u;
        return h;
    }
    sessions::AppSession& session() { return *host.app.session; }
    calcu::parts::LibraryParts& lib() { return host.part->libraryParts(); }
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

using calcu::dap::test::obj;
using calcu::dap::test::TestTransport;
using calcu::dap::test::Top;
using calcu::dap::test::lineOf;

// A DAP client over the test transport, with the fixture's DAP and debugger parts.
struct Client : calcu::dap::test::Client<Fixture> {
    explicit Client(Fixture& f)
        : calcu::dap::test::Client<Fixture>(f, *f.lib().dap(), f.lib().debugger().runControl(), cu1600::Settings::kDefaultDapPort,
                                            "c1403") {}
    Value breakpoints(const std::string& source, std::vector<int> lines) {
        Value::Array list;
        for (int l : lines) list.push_back(obj({{"line", Value(l)}}));
        return request("setBreakpoints", obj({{"source", obj({{"path", Value(path(source))}})}, {"breakpoints", Value(std::move(list))}}));
    }
};

// A program of the fixtures: `name`.bin with its listing `name`.dbg.json.
Value program(const std::string& name, const char* after) {
    return obj({{"bin", Value(path(name + ".bin"))}, {"listing", Value(path(name + ".dbg.json"))}, {"after", Value(after)}});
}
Value dapdemo(const char* after) { return program("dapdemo", after); }

// Attached with the fixture's preset and a program (dapdemo) loaded, stopped at its entry.
bool atEntry(Client& c, Value extra = Value(Value::Object{}), const std::string& name = "dapdemo") {
    c.begin();
    Value::Object args{{"preset", Value(path("dap-pc1403h.pc1403h"))}, {"program", program(name, "stopOnEntry")}};
    if (const auto* m = extra.members())
        for (const auto& kv : *m) args.push_back(kv);
    c.request("attach", Value(std::move(args)));
    c.request("configurationDone");
    const std::string reason = c.stopReason();
    if (reason != "entry") {
        std::fprintf(stderr, "  no stop at the entry (%s):\n", reason.empty() ? "none" : reason.c_str());
        for (const auto& o : c.output) std::fprintf(stderr, "    %s", o.c_str());
        std::fprintf(stderr, "    display: %s\n", calcu::sessions::writeJson(c.request("c1403/display-text")).c_str());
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
    CHECK(t.listening && *t.listening == cu1600::Settings::kDefaultDapPort);
    CHECK_EQ(part->status().status, std::string("Listening on 127.0.0.1:32168"));
    part->setTransport(nullptr);
}

TEST(dap1403_second_client_told_and_closed) {
    Fixture fx;
    Client c(fx);
    calcu::dap::DapReader r;
    r.feed(c.t.busy);
    const auto body = r.next();
    CHECK(body && body->find("Calc-U-1600 already has a debugger attached") != std::string::npos);
}

TEST(dap1403_hello_after_initialized) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    calcu::dap::test::checkHello(c, "c1403", "Calc-U-1600", std::string(cu1600::makeHarnessProduct()->version()));
}

// ── The attach keys ──────────────────────────────────────────────────────

TEST(dap1403_attach_keys_bank_model_cpu) {
    const auto& keys = c1403::attachKeys1403();
    std::string error;
    using calcu::dap::checkAttach;
    // A ROM bank's listing: the PC-1403's 08-0B, the PC-1360's 00-07, as the target writes it.
    CHECK(checkAttach(obj({{"path", Value("a.dbg.json")}, {"bank", Value("0x0a")}}), keys.listing, keys, &error));
    CHECK(checkAttach(obj({{"path", Value("a.dbg.json")}, {"bank", Value(3)}}), keys.listing, keys, &error));
    CHECK_EQ(calcu::dap::qualifierOf(obj({{"bank", Value(3)}}), keys.listing).describe(), std::string("bank 0x03"));
    CHECK(!checkAttach(obj({{"path", Value("a.dbg.json")}, {"bank", Value(12)}}), keys.listing, keys, &error));
    CHECK_EQ(error, std::string("Bad \"bank\": a number from &00 to &0B (&, 0x or $ for hex)"));
    const calcu::debugger::Qualifier q = calcu::dap::qualifierOf(obj({{"bank", Value("&0A")}}), keys.listing);
    CHECK_EQ(q.describe(), std::string("bank 0x0a"));
    // A program goes into RAM: no bank; the one CPU.
    CHECK(calcu::debugger::attach::find(keys.program, "bank") == nullptr);
    CHECK(checkAttach(obj({{"bin", Value("a.bin")}, {"cpu", Value("sc61860")}}), keys.program, keys, &error));
    CHECK(!checkAttach(obj({{"bin", Value("a.bin")}, {"cpu", Value("lh5801")}}), keys.program, keys, &error));
    // The models are every one of the product.
    const auto& product = cu1600::familyAttachKeys()(calcu::machine::ModelId{c1403::kPc1403H});
    for (const auto& m : cu1600::familiesCatalogue(cu1600::Models::Drawn).models())
        CHECK(checkAttach(obj({{"model", Value(m.model.value)}}), product.block, product, &error));
    CHECK(!checkAttach(obj({{"model", Value("PC-0000")}}), product.block, product, &error));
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
    CHECK_EQ(c.top().line, 8);
    CHECK_EQ(calcu::sessions::textOf(c.top().source, "name"), std::string("dapdemo.asm"));
    // The registers by name, in any case, in expressions and the Registers scope.
    CHECK(calcu::sessions::textOf(c.request("evaluate", obj({{"expression", Value("pc")}})), "result").rfind("0xE030", 0) == 0);
    CHECK(calcu::sessions::textOf(c.request("evaluate", obj({{"expression", Value("PC+1")}})), "result").rfind("0xE031", 0) == 0);
    CHECK(c.refusal("setVariable", obj({{"variablesReference", Value(1000 * 4 + 1)}, {"name", Value("A")}, {"value", Value("0x12")}})).empty());
    CHECK(calcu::sessions::textOf(c.request("evaluate", obj({{"expression", Value("a")}})), "result").rfind("0x12", 0) == 0);
    const Value regs = c.request("variables", obj({{"variablesReference", Value(1000 * 4 + 1)}}));
    const Value* list = regs.find("variables");
    CHECK(list && list->elements() && !list->elements()->empty() && calcu::sessions::textOf(list->elements()->front(), "name") == "A");
    // The defaults: the listing's lowest line with bytes, the load address as entry.
    const Value b = c.request("c1403/load", obj({{"bin", Value(path("dapdemo.bin"))}, {"listing", Value(path("dapdemo.dbg.json"))},
                                                 {"cleanStart", Value(false)}}));
    CHECK_EQ(calcu::sessions::textOf(b, "start"), std::string("0xE030"));
    CHECK_EQ(calcu::sessions::textOf(b, "end"), std::string("0xE055"));
    CHECK_EQ(calcu::sessions::textOf(b, "call"), std::string("CALL &E030"));
    const Value sub = c.request("c1403/load", obj({{"bin", Value(path("dapdemo.bin"))}, {"listing", Value(path("dapdemo.dbg.json"))},
                                                   {"entry", Value("SUB")}, {"cleanStart", Value(false)}}));
    CHECK_EQ(calcu::sessions::textOf(sub, "call"), std::string("CALL &E04E"));
    // A file whose header names a start address stops there.
    calcu::testing::TempFolder tmp("c1403-dap");
    const std::string saved = tmp.str() + "/STORE.BIN";
    calcu::testing::writeBytes(saved, {0xFF, 0x20, 0, 0, 0x10, 2, 0, 0, 0x30, 0xE0, 0, 0x31, 0xE0, 0, 0, 0x0F, 0x37, 0x37});
    const Value header = c.request("c1403/load", obj({{"bin", Value(saved)}, {"cleanStart", Value(false)}}));
    CHECK_EQ(calcu::sessions::textOf(header, "start"), std::string("0xE030"));
    CHECK_EQ(calcu::sessions::textOf(header, "call"), std::string("CALL &E031"));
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
    CHECK(list && list->elements() && calcu::sessions::boolOf(list->elements()->front(), "verified") &&
          calcu::sessions::intOf(list->elements()->front(), "line") == 23);
    CHECK_EQ(c.stoppedBy("continue"), std::string("breakpoint"));
    CHECK_EQ(c.top().line, 23);
}

// Needs the SC61860 target's step over and out (core/Debug/Sc61860Debugging:
// CALL and CAL as calls, RTN as the return).
TEST(dap1403_step_over_a_call_and_out_of_it) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atEntry(c));
    CHECK(!c.stoppedBy("next").empty());
    CHECK_EQ(c.top().line, 9);    // CALL SUB
    CHECK(!c.stoppedBy("next").empty());
    CHECK_EQ(c.top().line, 10);   // over it: SUB ran (A = 7 stored at DATA)
    const Value data = c.request("evaluate", obj({{"expression", Value("[DATA]")}, {"context", Value("watch")}}));
    CHECK(calcu::sessions::textOf(data, "result").rfind("0x07", 0) == 0);
    // Into SUB by its breakpoint, then out of it: back after the CALL.
    c.breakpoints("dapdemo.asm", {24});
    c.request("c1403/load", dapdemo("stopOnEntry"));
    CHECK(!c.stopReason().empty());
    CHECK(!c.stoppedBy("continue").empty());
    CHECK_EQ(c.top().line, 24);
    c.breakpoints("dapdemo.asm", {});
    CHECK_EQ(c.stoppedBy("stepOut"), std::string("step"));
    CHECK_EQ(c.top().line, 10);
}

// The listing of a ROM bank binds to its bank: the breakpoint at 5D97 holds
// only while bank 0A is in, so the call with bank 0B passes it.
TEST(dap1403_rom_bank_listing_breakpoint_only_while_its_bank) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    const Value listings(Value::Array{obj({{"path", Value(path("rom0a.dbg.json"))}, {"bank", Value("0x0a")}})});
    CHECK(atEntry(c, obj({{"listings", listings}})));
    CHECK(!c.said("don't match"));   // bank 0A's bytes at 5D97, read without switching
    const Value bps = c.breakpoints("rom0a.asm", {8});
    const Value* list = bps.find("breakpoints");
    CHECK(list && list->elements() && calcu::sessions::boolOf(list->elements()->front(), "verified"));
    CHECK(list && list->elements() && calcu::sessions::textOf(list->elements()->front(), "message") == "Only while bank 0x0a");
    CHECK_EQ(c.stoppedBy("continue"), std::string("breakpoint"));
    CHECK_EQ(calcu::sessions::textOf(c.top().source, "name"), std::string("rom0a.asm"));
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
    CHECK(calcu::sessions::isArray(text.find("indicators")));
    CHECK(calcu::sessions::intOf(text, "notText", -1) >= 0);
    c.request("initialize");
    c.request("attach", obj({{"preset", Value(path("dap-pc1403h.pc1403h"))}}));
    c.request("configurationDone");
    fx.runFor(0.5);
    const Value ready = c.request("c1403/display-text");
    const Value* lines = ready.find("rows");
    CHECK(lines && lines->elements() && !lines->elements()->empty() &&
          calcu::sessions::textOf(Value::object({{"x", lines->elements()->front()}}), "x").find('>') != std::string::npos);
    c.request("c1403/reset", obj({{"kind", Value("allReset")}}));
    CHECK_EQ(c.stopReason(), std::string("entry"));
    CHECK(c.rc().paused());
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
    c.request("c1403/load", obj({{"bin", Value(path("data.bin"))}, {"listing", Value(path("data.dbg.json"))}, {"after", Value("none")}}));
    CHECK(c.said("Clean start: Cold boot"));
    CHECK(fx.machine() && fx.machine()->model().value == "PC-1403");
    CHECK(c.said("Loaded data.bin at E030-E04D; start with CALL &E04B"));   // its ENTRY
}

// An attach starts any model the apps draw, without a preset.
TEST(dap1403_attaches_to_every_model) {
    c1403::test::forEachModel([](const c1403::Model1403& m) {
        if (!m.gui) return;
        Fixture fx;
        CHECK(fx.started());
        Client c(fx);
        c.begin();
        c.request("attach", obj({{"model", Value(m.id)}}));
        c.request("configurationDone");
        CHECK(fx.machine() && fx.machine()->model().value == m.id);
        CHECK(!calcu::sessions::writeJson(c.request("c1403/display-text")).empty());
    });
}

// ── ROM code: published sources, documents disassembled on the fly ───────

namespace {


// Stopped on dapdemo's first CALL $5D97 (bank 0B in), then one stepIn into it.
bool intoRom(Client& c, Value extra = Value(Value::Object{})) {
    if (!atEntry(c, std::move(extra))) return false;
    c.breakpoints("dapdemo.asm", {13});
    if (c.stoppedBy("continue").empty() || c.top().line != 13) return false;
    c.breakpoints("dapdemo.asm", {});
    return c.stoppedBy("stepIn") == "step";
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
    const Top t = c.top();
    const std::int64_t ref = calcu::sessions::intOf(t.source, "sourceReference", 0);
    CHECK(ref > 0);
    CHECK(!t.source.find("path"));
    CHECK_EQ(calcu::sessions::textOf(t.source, "name"), std::string("5D97 (bank 0x0b).asm"));
    CHECK(t.name.rfind("5D97", 0) == 0);
    const Value doc = c.request("source", obj({{"source", t.source}, {"sourceReference", Value(ref)}}));
    const std::string text = calcu::sessions::textOf(doc, "content");
    CHECK(lineOf(text, t.line).find("; 5D97  37") != std::string::npos);
    CHECK(lineOf(text, t.line).find("\trtn ") != std::string::npos);
    CHECK(c.refusal("source", obj({{"sourceReference", Value(9999)}})).find("No source") != std::string::npos);
    // The history keeps the CALL at its line of dapdemo.asm, subtle.
    const Value st = c.request("stackTrace", obj({{"threadId", Value(1)}, {"startFrame", Value(1)}, {"levels", Value(1)}}));
    const Value* frames = st.find("stackFrames");
    CHECK(frames && frames->elements() && !frames->elements()->empty());
    if (frames && frames->elements() && !frames->elements()->empty()) {
        const Value& call = frames->elements()->front();
        CHECK_EQ(calcu::sessions::textOf(call, "presentationHint"), std::string("subtle"));
        CHECK_EQ(calcu::sessions::intOf(call, "line"), std::int64_t(13));
    }
    // A breakpoint in the document: only while bank 0B is in.
    const Value bps = c.request("setBreakpoints", obj({{"source", t.source},
                                                        {"breakpoints", Value(Value::Array{obj({{"line", Value(t.line)}})})}}));
    const Value* list = bps.find("breakpoints");
    CHECK(list && list->elements() && calcu::sessions::boolOf(list->elements()->front(), "verified"));
    CHECK(list && list->elements() && calcu::sessions::textOf(list->elements()->front(), "message") == "Only while bank 0x0b");
    c.request("c1403/load", dapdemo("stopOnEntry"));
    CHECK(!c.stopReason().empty());
    CHECK_EQ(c.stoppedBy("continue"), std::string("breakpoint"));
    const Top again = c.top();
    CHECK_EQ(calcu::sessions::intOf(again.source, "sourceReference", 0), ref);   // the same document
    CHECK_EQ(again.line, t.line);
    c.request("continue", obj({{"threadId", Value(1)}}));
    fx.runFor(1);
    CHECK_EQ(c.count("stopped"), 0);   // bank 0A's 5D97 passes it
}

// With `romSources` naming a folder with an excerpt of the bank's ROM
// source: frame 0 is its line.
TEST(dap1403_step_into_rom_shows_its_rom_source) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    const std::string folder = calcu::files::fromPath(fs::absolute("sc61860/tests/fixtures/rom-sources"));
    CHECK(intoRom(c, obj({{"romSources", Value(folder)}})));
    CHECK(!c.said("ROM source "));   // a source taken is not told
    // Its .dbg.json is stale (a stand-in): told, and the comments give the lines.
    CHECK(c.said("PC1403-BANK0B.dbg.json is not used (the source changed since it was written (MD5))"));
    const Top t = c.top();
    CHECK_EQ(calcu::sessions::textOf(t.source, "path"),
             calcu::files::fromPath(fs::absolute("sc61860/tests/fixtures/rom-sources/PC1403-BANK0B.asm").lexically_normal()));
    CHECK_EQ(t.line, 22);   // RTN  ; 5D97  37
    // Its labels name the code.
    const Value dis = c.request("disassemble", obj({{"memoryReference", Value("0x5D95")}, {"instructionCount", Value(1)}}));
    const Value* ins = dis.find("instructions");
    CHECK(ins && ins->elements() && calcu::sessions::textOf(ins->elements()->front(), "symbol") == "L5D95");
}

// Calc-U-SDK's ROM sources, each with its .dbg.json: the source binds
// from the debug info (no note), frame 0 on the line of 5D97 (skipped
// without the SDK checkout beside this one).
TEST(dap1403_step_into_rom_shows_the_sdk_source_from_its_debug_info) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    const fs::path folder = fs::path(CALCU_SDK_DIR) / "machines/pc1403/disasm";
    SKIP_UNLESS(fs::is_directory(folder), "Calc-U-SDK is not at hand");
    const fs::path bank0b = (folder / "pc1403h/PC1403-BANK0B.asm").lexically_normal();
    int line = 0;   // the line of 5D97 in the source
    {
        std::ifstream in(bank0b);
        std::string text;
        for (int n = 1; std::getline(in, text); n++)
            if (text.find("; 5D97  ") != std::string::npos) {
                line = n;
                break;
            }
    }
    CHECK(line > 0);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(intoRom(c, obj({{"romSources", Value(folder.string())}})));
    CHECK(!c.said("is not used"));
    const Top t = c.top();
    CHECK_EQ(calcu::sessions::textOf(t.source, "path"), bank0b.string());
    CHECK_EQ(t.line, line);
}

// Without `romSources`, a PC-1401 ROM stop: a document made on the fly.
TEST(dap1403_pc1401_rom_stop_has_a_source) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"model", Value("PC-1401")}, {"stopOnEntry", Value(true)}}));
    c.request("configurationDone");
    CHECK(!c.stopReason().empty());
    CHECK(!c.stoppedBy("stepIn").empty());
    const Top t = c.top();
    CHECK(calcu::sessions::intOf(t.source, "sourceReference", 0) > 0);
    CHECK(t.line > 0);
}

// Calc-U-SDK's PC-1401 sources: a stop in its ROM is on a line of one of
// them, bound from its debug info (skipped without the SDK checkout).
TEST(dap1403_pc1401_rom_stop_shows_the_sdk_source) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    const fs::path folder = (fs::path(CALCU_SDK_DIR) / "machines/pc1401/disasm").lexically_normal();
    SKIP_UNLESS(fs::is_directory(folder), "Calc-U-SDK is not at hand");
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"model", Value("PC-1401")}, {"stopOnEntry", Value(true)},
                             {"romSources", Value(folder.string())}}));
    c.request("configurationDone");
    CHECK(!c.stopReason().empty());
    CHECK(!c.said("is not used"));
    CHECK(!c.said("is the source of a ROM of this machine"));
    const Top t = c.top();
    const std::string path = calcu::sessions::textOf(t.source, "path");
    CHECK(path.rfind((folder / "pc1401").string(), 0) == 0);
    CHECK(t.line > 0);
}

// Of the ROM sources of both PC-1360 versions those of the running version
// bind: a breakpoint in bank 0 holds in its file, not in the other's.
TEST(dap1403_rom_sources_of_the_running_version) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), kNoRoms);
    const fs::path folder = (fs::path(CALCU_SDK_DIR) / "machines/pc1360/disasm").lexically_normal();
    const fs::path v5 = folder / "pc1360/PC1360-B0.asm", v2 = folder / "pc1360v2/PC1360V2-B0.asm";
    SKIP_UNLESS(fs::exists(v5) && fs::exists(v2), "Calc-U-SDK is not at hand");
    const calcu::testing::TempFolder tmp("c1360-dap-version");
    for (const auto& [version, own, other] : {std::tuple{"5", v5, v2}, std::tuple{"2", v2, v5}}) {
        const std::string preset = tmp.str() + "/v.pc1360";
        calcu::testing::writeText(preset, std::string("format-version: 2\nmodel: PC-1360:") + version + "\n");
        Fixture fx;
        CHECK(fx.started());
        Client c(fx);
        c.begin();
        c.request("attach", obj({{"preset", Value(preset)}, {"romSources", Value(calcu::files::fromPath(folder))}}));
        const auto holds = [&c](const fs::path& source) {
            const std::vector<std::uint8_t> text = calcu::testing::readBytes(source);
            const std::string all(text.begin(), text.end());
            const auto at = static_cast<std::ptrdiff_t>(std::min(all.find("; 41D7  010D"), all.size()));   // LIJ 0D in both
            const int line = 1 + static_cast<int>(std::count(all.begin(), all.begin() + at, '\n'));
            const Value bps = c.request("setBreakpoints",
                                        obj({{"source", obj({{"path", Value(calcu::files::fromPath(source))}})},
                                             {"breakpoints", Value(Value::Array{obj({{"line", Value(line)}})})}}));
            const Value* list = bps.find("breakpoints");
            return list && list->elements() && calcu::sessions::boolOf(list->elements()->front(), "verified");
        };
        CHECK(holds(own));
        CHECK(!holds(other));
    }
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
    const Top t = c.top();
    const std::int64_t ref = calcu::sessions::intOf(t.source, "sourceReference", 0);
    CHECK(ref > 0);
    const std::string text =
        calcu::sessions::textOf(c.request("source", obj({{"source", t.source}, {"sourceReference", Value(ref)}})), "content");
    CHECK(lineOf(text, t.line).find("\tjp 0x40") != std::string::npos);
    CHECK(lineOf(text, t.line).find("; FF8C  7940") != std::string::npos);
    CHECK(lineOf(text, t.line + 1).empty());   // nothing after the JP
    CHECK(text.find("FF8C-FF8E") != std::string::npos);
}

// Steps through the ROM's bank switching: farcall's CALL &1D46 (a far call
// of B08:LINE_CLEAR, 5A4E). A step in stops in the routine, a step out right
// after the CALL; asked to be verbose, the step in stops at the stub.
namespace {
bool atFarCall(Client& c) { return atEntry(c, Value(Value::Object{}), "farcall") && c.top().line == 8; }
bool stepped(Client& c, const char* command, Value::Object args = {}) { return c.stoppedBy(command, std::move(args)) == "step"; }
} // namespace

TEST(dap1403_step_in_and_out_pass_the_bank_switching) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atFarCall(c));
    CHECK(stepped(c, "stepIn"));
    CHECK(c.top().name.rfind("5A4E", 0) == 0);   // B08:LINE_CLEAR, the stub and the switch run
    CHECK(stepped(c, "stepOut"));
    const Top back = c.top();
    CHECK_EQ(back.line, 9);   // the RTN after the CALL: the way back runs too
    CHECK(calcu::sessions::textOf(back.source, "path").find("farcall") != std::string::npos);
}

TEST(dap1403_verbose_step_in_stops_at_the_stub) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atFarCall(c));
    CHECK(stepped(c, "stepIn", {{"verbose", Value(true)}}));
    CHECK(c.top().name.rfind("1D46", 0) == 0);   // FAR_LINE_CLEAR
    // Inside the switching a step is plain: one line, the stub's next.
    CHECK(stepped(c, "stepIn"));
    CHECK(c.top().name.rfind("1D48", 0) == 0);   // FARCALL_08
}

// The same on the PC-1360, both ROM versions, and the PC-1475, by the two ways a
// far call is reached: the fixed entry 1EE4 (CPU:JT_FN_ABS) and a stub of
// bank 0 (FAR_KW_TROFF), each called from E030 with bank 0 in. The routines
// are FN_ABS and KW_TROFF of the listings (Calc-U-SDK machines/).
TEST(dap1403_steps_pass_the_bank_switching_of_the_eight_bank_roms) {
    struct Case {
        const char* model;
        const char* version;
        std::uint16_t call;
        const char* routine;
    };
    const Case cases[] = {
        {c1403::kPc1360, ":5", 0x1EE4, "72AB"}, {c1403::kPc1360, ":5", 0x4237, "5104"},
        {c1403::kPc1360, ":2", 0x1EE4, "72A8"}, {c1403::kPc1360, ":2", 0x4237, "5104"},
        {c1403::kPc1475, "", 0x1EE4, "6E37"},   {c1403::kPc1475, "", 0x4235, "4F36"},
    };
    const calcu::testing::TempFolder tmp("c1403-dap-far-call");
    for (const Case& k : cases) {
        if (!c1403::test::romsFor(k.model)) {
            testharness::skip(c1403::test::noRoms(k.model));
            continue;
        }
        const int failed = testharness::failCount();
        // Y answers RAM CARD S1 CLEAR O.K. ?; the ROM then sets up the JP of its far calls.
        const std::string preset = tmp.str() + "/far-call" + calcu::settings::presetSuffix(k.model);
        calcu::testing::writeText(preset, std::string("format-version: 2\nmodel: ") + k.model + k.version +
                                              "\nslot-1: { name: RAM card 32 KB }\nkeys:\n  - key: y\n  - let-it-finish:\n");
        Fixture fx;
        CHECK(fx.started());
        Client c(fx);
        c.begin();
        c.request("attach", obj({{"preset", Value(preset)}}));
        c.request("configurationDone");
        CHECK(!c.stoppedBy("pause").empty());
        const auto write = [&c](const char* at, std::string bytes) {
            CHECK(c.refusal("writeMemory", obj({{"memoryReference", Value(at)}, {"data", Value(calcu::sessions::base64(bytes))}})).empty());
        };
        const auto from = [&](const char* pc) {
            CHECK(c.refusal("setVariable", obj({{"variablesReference", Value(1000 * 4 + 1)}, {"name", Value("PC")}, {"value", Value(pc)}}))
                      .empty());
        };
        write("0xE030", {'\x78', static_cast<char>(k.call >> 8), static_cast<char>(k.call & 0xFF), '\x37'});   // CALL; RTN
        write("0x3400", std::string(1, '\0'));   // the bank register
        from("0xE030");
        const std::vector<std::string> bank = fx.bankNow();
        CHECK(stepped(c, "stepIn"));
        CHECK_EQ(c.top().name.substr(0, 4), std::string(k.routine));
        CHECK(fx.bankNow() != bank || k.call == 0x1EE4);
        CHECK(stepped(c, "stepOut"));
        CHECK_EQ(c.top().name.substr(0, 4), std::string("E033"));   // right after the CALL
        CHECK(fx.bankNow() == bank);
        from("0xE030");
        CHECK(stepped(c, "next"));
        CHECK_EQ(c.top().name.substr(0, 4), std::string("E033"));
        if (testharness::failCount() != failed)
            std::fprintf(stderr, "  on the %s%s, CALL %04X\n", k.model, k.version, static_cast<unsigned>(k.call));
    }
}

// ── A program in memory, edit and continue ──────────────────────────────
//
// tests/fixtures/cuasm/dapdemo.* and its edits made with cuasm (README.md
// there): -e1 `lia 6` for `lia 5` (line 8), -e2 that with a `nopw` added
// as line 9, -e3 that without the second `inca` of SUB (line 25).

namespace {

const std::string kCuasm = "sc61860/tests/fixtures/cuasm/";
std::string cuasmPath(const std::string& name) { return fs::absolute(kCuasm + name).lexically_normal().string(); }

// `name`.dbg.json with its output's bytes (`name`.bin) as `data`: what the
// extension sends; the paths it names are those of dapdemo.asm.
Value inMemory(const std::string& name, Value::Object more = {}) {
    Value record = *calcu::sessions::parseJson(calcu::testing::readText(cuasmPath(name + ".dbg.json")));
    Value::Object r = *record.members();
    for (auto& [key, v] : r)
        if (key == "outputs") {
            Value::Array outputs = *v.elements();
            Value::Object o = *outputs.front().members();
            o.push_back({"data", Value(calcu::sessions::base64(calcu::testing::readText(cuasmPath(name + ".bin"))))});
            outputs.front() = Value(std::move(o));
            v = Value(std::move(outputs));
        }
    more.push_back({"debugInfo", Value(std::move(r))});
    more.push_back({"debugInfoDir", Value(fs::absolute(kCuasm).lexically_normal().string())});
    return Value(std::move(more));
}

Value edits(int line, int deleted, int inserted) {
    return Value(Value::Array{obj({{"path", Value(cuasmPath("dapdemo.asm"))},
                                   {"edits", Value(Value::Array{obj({{"line", Value(line)}, {"deleted", Value(deleted)},
                                                                     {"inserted", Value(inserted)}})})}})});
}

} // namespace

TEST(dap1403_program_in_memory_and_edit_and_continue) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    c.begin();
    c.request("attach", obj({{"preset", Value(path("dap-pc1403h.pc1403h"))},
                             {"program", inMemory("dapdemo", {{"after", Value("stopOnEntry")}})}}));
    c.request("configurationDone");
    CHECK_EQ(c.stopReason(), std::string("entry"));
    CHECK(c.said("Loaded dapdemo.asm at E030-E055; start with CALL &E030"));
    CHECK_EQ(calcu::sessions::textOf(c.top().source, "path"), cuasmPath("dapdemo.asm"));
    CHECK_EQ(c.top().line, 8);
    // Stopped in SUB, at its second inca (E04F).
    Value::Array bp{obj({{"line", Value(24)}})};
    c.request("setBreakpoints", obj({{"source", obj({{"path", Value(cuasmPath("dapdemo.asm"))}})}, {"breakpoints", Value(std::move(bp))}}));
    CHECK_EQ(c.stoppedBy("continue"), std::string("breakpoint"));
    CHECK_EQ(c.top().line, 24);

    // A constant changed (line 8): applied, nothing moves.
    Value::Object a1 = *inMemory("dapdemo-e1").members();
    a1.push_back({"changes", edits(8, 1, 1)});
    const Value r1 = c.request("c1403/apply", Value(std::move(a1)));
    CHECK_EQ(calcu::sessions::textOf(r1, "start"), std::string("0xE030"));
    CHECK(!r1.find("pc") && !r1.find("moved"));
    CHECK(c.said("Applied dapdemo.asm: E030-E055"));
    CHECK(calcu::sessions::textOf(c.request("evaluate", obj({{"expression", Value("[0xE031]")}})), "result").rfind("0x06", 0) == 0);
    CHECK(c.event("invalidated").has_value());
    CHECK_EQ(c.top().line, 24);

    // An instruction added before the PC (line 9): the PC moves, SUB with it.
    Value::Object a2 = *inMemory("dapdemo-e2").members();
    a2.push_back({"changes", edits(9, 0, 1)});
    const Value r2 = c.request("c1403/apply", Value(std::move(a2)));
    CHECK_EQ(calcu::sessions::textOf(r2, "pc"), std::string("0xE050"));
    const Value* moved = r2.find("moved");
    CHECK(moved && calcu::sessions::textOf(*moved, "name") == "SUB" && calcu::sessions::intOf(*moved, "by") == 1 &&
          calcu::sessions::intOf(*moved, "line") == 23);
    CHECK(c.said("Labels moved by +1 from SUB (dapdemo.asm:23) on: return addresses on the stack"));
    CHECK(c.said("Applied dapdemo.asm: E030-E056; PC E04F → E050"));
    CHECK_EQ(c.top().line, 25);
    CHECK(calcu::sessions::textOf(c.request("evaluate", obj({{"expression", Value("pc")}})), "result").rfind("0xE050", 0) == 0);

    // The PC's line deleted (line 25): refused, nothing changes.
    Value::Object a3 = *inMemory("dapdemo-e3").members();
    a3.push_back({"changes", edits(25, 1, 0)});
    CHECK_EQ(c.refusal("c1403/apply", Value(std::move(a3))), std::string("Not applied: the PC's line dapdemo.asm:25 was deleted"));
    CHECK_EQ(c.top().line, 25);

    // Moved labels refused by setting: e1 again moves SUB back.
    Value::Object a4 = *inMemory("dapdemo-e1", {{"movedLabels", Value("refuse")}}).members();
    a4.push_back({"changes", edits(9, 1, 0)});
    CHECK(c.refusal("c1403/apply", Value(std::move(a4))).rfind("Not applied: Labels moved by -1 from SUB (dapdemo.asm:24) on", 0) == 0);
}

TEST(dap1403_apply_needs_a_program_in_memory) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atEntry(c));   // loaded from files
    CHECK_EQ(c.refusal("c1403/apply", inMemory("dapdemo-e1")),
             std::string("Not applied: no program was loaded in this session with debugInfo"));
    // debugInfo does not go with bin.
    const std::string why = c.refusal("c1403/load", inMemory("dapdemo", {{"bin", Value(path("dapdemo.bin"))}}));
    CHECK_EQ(why, std::string("Bad \"debugInfo\": it brings the program and its listing; leave out \"bin\""));
}

// A record whose `machines` (the source's `.machine`) name other models
// than the one the clean start gave: refused by them, nothing loaded.
TEST(dap1403_program_for_another_model_is_refused) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atEntry(c));
    Value program = inMemory("dapdemo");
    Value::Object p = *program.members();
    for (auto& [key, v] : p)
        if (key == "debugInfo") {
            Value::Object info = *v.members();
            info.push_back({"machines", Value(Value::Array{Value("pc1401"), Value("pc1402")})});
            v = Value(std::move(info));
        }
    CHECK_EQ(c.refusal("c1403/load", Value(std::move(p))),
             std::string("Load failed: dapdemo.asm is for the PC-1401 and PC-1402; this is a PC-1403H."));
}

// ── The RAM cards a source names (.mem1, .mem2) ─────────────────────────

namespace {

// dapdemo in memory (E030, inside a card of 8 KB or more in slot 1), its
// record with `mem`: {"mem1": ["card8k"]}.
Value withCards(std::vector<std::pair<const char*, const char*>> cards) {
    Value::Object p = *inMemory("dapdemo", {{"after", Value("none")}}).members();
    Value::Object mem;
    for (const auto& [directive, card] : cards) mem.push_back({directive, Value(Value::Array{Value(card)})});
    for (auto& [key, v] : p)
        if (key == "debugInfo") {
            Value::Object info = *v.members();
            calcu::sessions::put(info, "mem", Value(std::move(mem)));
            v = Value(std::move(info));
        }
    return Value(std::move(p));
}

// "RAM-8K RAM-2K": the cards in slot 1 and slot 2 ("-": none).
std::string cardsIn(Fixture& fx) {
    std::string out;
    for (const char* slot : {c1403::kSlot1, c1403::kSlot2}) {
        std::string card = "-";
        if (fx.machine())
            for (const calcu::machine::PlugEntry& a : fx.machine()->plugged().byPlace)
                if (a.place.steps.front().value == slot) card = a.peripheral.value;
        out += (out.empty() ? "" : " ") + card;
    }
    return out;
}

struct PresetFile {
    calcu::testing::TempFolder folder{"c1403-dap-cards"};
    Value operator()(const std::string& name, const std::string& text) const {
        const fs::path p = folder.path() / name;
        calcu::testing::writeText(p.string(), "format-version: 2\n" + text);
        return Value(p.generic_string());
    }
};

} // namespace

// Without a preset in the request: the model's startup preset, the source's
// card for its 32 KB.
TEST(dap1403_source_card_over_the_startup_preset) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    c.begin();
    const std::string startup = fs::absolute("examples/pc1360/startup/default-pc1360.pc1360").lexically_normal().generic_string();
    fx.settings.set("preset", "PC-1360", startup);
    c.request("attach", obj({{"model", Value("PC-1360")}, {"program", withCards({{"mem1", "card8k"}})}}));
    CHECK(c.said("Clean start: startup preset " + startup + ", with the source's .mem1 card8k"));
    CHECK(c.said("Loaded dapdemo.asm at E030-E055"));
    CHECK_EQ(cardsIn(fx), std::string("RAM-8K -"));
}

// No startup preset either: the PC-1360 with the source's card alone, which
// waits at RAM CARD S1 CLEAR O.K. ?; no code goes in before that is answered.
TEST(dap1403_source_card_without_a_startup_preset) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    c.begin();
    const std::string why = c.refusal("attach", obj({{"model", Value("PC-1360")}, {"program", withCards({{"mem1", "card8k"}})}}));
    CHECK(why.find("does not fit into the RAM") != std::string::npos);
    CHECK(c.said("Clean start: the built-in PC-1360, with the source's .mem1 card8k"));
    CHECK_EQ(cardsIn(fx), std::string("RAM-8K -"));
}

// Over a preset's cards, and in a slot the preset leaves empty.
TEST(dap1403_source_cards_over_the_presets) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    c.begin();
    const PresetFile file;
    const Value bare = file("bare.pc1360", "model: PC-1360\n");
    const Value both = file("both.pc1360", "model: PC-1360\nslot-1: { name: RAM card 16 KB }\nslot-2: { name: RAM card 4 KB }\n");
    c.request("attach", obj({{"preset", both}, {"program", withCards({{"mem1", "card8k"}})}}));
    CHECK(c.said("with the source's .mem1 card8k"));
    CHECK_EQ(cardsIn(fx), std::string("RAM-8K RAM-4K"));
    const auto restarted = [&](const Value& preset, Value program) {
        c.request("restart", obj({{"arguments", obj({{"preset", preset}, {"program", std::move(program)}})}}));
        return cardsIn(fx);
    };
    CHECK_EQ(restarted(both, withCards({{"mem2", "card2k"}})), std::string("RAM-16K RAM-2K"));
    CHECK_EQ(restarted(both, withCards({{"mem1", "card32k"}, {"mem2", "card8k"}})), std::string("RAM-32K RAM-8K"));
    CHECK_EQ(restarted(both, withCards({})), std::string("RAM-16K RAM-4K"));
    CHECK_EQ(restarted(bare, withCards({{"mem1", "card8k"}})), std::string("RAM-8K -"));
    CHECK_EQ(restarted(bare, withCards({{"mem1", "card32k"}, {"mem2", "card16k"}})), std::string("RAM-32K RAM-16K"));
}

TEST(dap1403_source_cards_refused) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    c.begin();
    const PresetFile file;
    const Value preset = file("bare.pc1360", "model: PC-1360\n");
    const auto refused = [&](const Value& p, Value program) {
        return c.refusal("attach", obj({{"preset", p}, {"program", std::move(program)}}));
    };
    CHECK_EQ(refused(preset, withCards({{"mem", "card8k"}})),
             std::string("Clean start failed: The PC-1360 takes .mem1 and .mem2, not the source's .mem."));
    CHECK_EQ(refused(preset, withCards({{"mem1", "card3k"}})),
             std::string("Clean start failed: The source's .mem1 names card3k, a module Calc-U-1600 does not have."));
    CHECK_EQ(refused(Value(path("dap-pc1403h.pc1403h")), withCards({{"mem1", "card8k"}})),
             std::string("Clean start failed: The PC-1403H takes no memory module (the source's .mem1)."));
}

// While stopped: memory written (RAM, and the internal RAM as the second
// space, 0x100000 + its cell), read back by expressions.
TEST(dap1403_write_memory_while_stopped) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atEntry(c));
    const Value w = c.request("writeMemory", obj({{"memoryReference", Value("0xE060")}, {"data", Value(calcu::sessions::base64("\x5A\xA5"))}}));
    CHECK_EQ(calcu::sessions::intOf(w, "bytesWritten"), std::int64_t(2));
    CHECK(c.event("memory").has_value());
    CHECK(calcu::sessions::textOf(c.request("evaluate", obj({{"expression", Value("w[0xE060]")}})), "result").rfind("0xA55A", 0) == 0);
    c.request("writeMemory", obj({{"memoryReference", Value("0x100010")}, {"data", Value(calcu::sessions::base64("\x42"))}}));
    CHECK(calcu::sessions::textOf(c.request("evaluate", obj({{"expression", Value("#[0x10]")}})), "result").rfind("0x42", 0) == 0);
    // ROM is not writable.
    CHECK_EQ(c.refusal("writeMemory", obj({{"memoryReference", Value("0x0010")}, {"data", Value(calcu::sessions::base64(std::string(1, char(0))))}})),
             std::string("Memory at 0x0010 isn't writable"));
}

// ── The Debug Console's mini-assembler (docs/DAP.md, Debug Console commands) ──

namespace {

// A line of the Debug Console (`evaluate`, context `repl`) on thread 1's
// live frame: the reply (null without one).
std::optional<Value> repl(Client& c, const std::string& line) {
    return c.response(c.send("evaluate", obj({{"expression", Value(line)}, {"context", Value("repl")}, {"frameId", Value(1000)}})));
}
std::string replResult(Client& c, const std::string& line) {
    const auto r = repl(c, line);
    if (!r || !calcu::sessions::boolOf(*r, "success")) {
        std::fprintf(stderr, "  %s: %s\n", line.c_str(), r ? calcu::sessions::textOf(*r, "message").c_str() : "no response");
        return {};
    }
    const Value* b = r->find("body");
    return b ? calcu::sessions::textOf(*b, "result") : std::string();
}
std::string replRefusal(Client& c, const std::string& line) {
    const auto r = repl(c, line);
    if (!r) return "(no response)";
    return calcu::sessions::boolOf(*r, "success") ? std::string() : calcu::sessions::textOf(*r, "message");
}
std::string byteAt(Client& c, const std::string& addr) {
    return calcu::sessions::textOf(c.request("evaluate", obj({{"expression", Value("[" + addr + "]")}, {"context", Value("watch")}})), "result");
}
using c1403::test::has;

} // namespace

// `asm ADDR insn; insn` writes at once and prints each instruction as the
// disassembly shows it; the listing's symbols assemble (`call SUB`), the
// write is told as `memory`, and expressions see the bytes.
TEST(dap1403_asm_one_line_writes_and_prints) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atEntry(c));
    const std::string out = replResult(c, "asm 0xE060 lia 5; call SUB; rtn");
    CHECK(has(out, "E060  02 05"));
    CHECK(has(out, "E062  78 E0 4E"));
    CHECK(has(out, "call SUB"));   // named as the disassembly names it
    CHECK(has(out, "E065  37"));
    CHECK(has(out, "rtn"));
    const auto mem = c.event("memory");
    CHECK(mem && calcu::sessions::textOf(*mem, "memoryReference") == "0xE060" && calcu::sessions::intOf(*mem, "count") == 6);
    CHECK(byteAt(c, "0xE062").rfind("0x78", 0) == 0);
    // ADDR is an expression: a symbol, $pc.
    CHECK(has(replResult(c, "asm DATA+0x10 nopw"), "E065  4D"));
    CHECK(has(replResult(c, "asm $pc+0x40 nopw"), "E070  4D"));
    // Not a command: an expression as before.
    CHECK(replResult(c, "DATA").rfind("0xE055", 0) == 0);
}

// `asm ADDR` alone: a line each, written as entered at the next address; a
// line that fails is reported and the lines before it stay; the block goes
// on at the same address. Its labels are session symbols afterwards.
TEST(dap1403_asm_block_keeps_lines_before_a_failure_and_its_labels) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atEntry(c));
    CHECK(has(replResult(c, "asm 0xE070"), "Assembling at E070"));
    CHECK(has(replResult(c, "twice: inca"), "E070  twice:"));
    CHECK(has(replRefusal(c, "frobnicate 3"), "The block goes on at E071"));
    CHECK(c.said("frobnicate"));   // cuasm's diagnostics, important
    CHECK(has(replResult(c, "inca"), "E071  42"));
    CHECK(has(replResult(c, "rtn"), "E072  37"));
    CHECK(has(replResult(c, "."), "End of the block at E073"));
    CHECK(byteAt(c, "0xE070").rfind("0x42", 0) == 0);
    CHECK(byteAt(c, "0xE072").rfind("0x37", 0) == 0);
    // The label is a session symbol: in asm, in expressions.
    CHECK(has(replResult(c, "asm 0xE080 call twice"), "78 E0 70"));
    CHECK(replResult(c, "twice").rfind("0xE070", 0) == 0);
}

// ROM and I/O are refused with nothing written; a running machine too; `asm undo`
// takes back the latest write, `asm undo all` every one, newest first.
TEST(dap1403_asm_refusals_and_undo) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atEntry(c));
    const std::string rom = byteAt(c, "0x0010");
    CHECK(has(replRefusal(c, "asm 0x0010 nopw"), "can't be written"));
    CHECK_EQ(byteAt(c, "0x0010"), rom);
    // The bank latch (3C00) is I/O: refused without a store, the bank stays.
    const std::vector<std::string> bank = fx.bankNow();
    CHECK(has(replRefusal(c, "asm 0x3C00 nopw"), "3C00 is I/O"));
    CHECK(fx.bankNow() == bank);
    CHECK(has(replRefusal(c, "asm 0xE060 nopw; .org 0xE000"), "leave out .org"));
    CHECK(has(replRefusal(c, "asm undo"), "Nothing to undo"));

    const std::string e060 = byteAt(c, "0xE060"), e061 = byteAt(c, "0xE061");
    CHECK(!replResult(c, "asm 0xE060 nopw").empty());
    CHECK(!replResult(c, "asm 0xE061 nopw").empty());
    CHECK(byteAt(c, "0xE061").rfind("0x4D", 0) == 0);
    CHECK(has(replResult(c, "asm undo"), "Undone: E061 (1 byte)"));
    CHECK_EQ(byteAt(c, "0xE061"), e061);
    CHECK(byteAt(c, "0xE060").rfind("0x4D", 0) == 0);
    CHECK(!replResult(c, "asm 0xE061 incb; incb").empty());
    const std::string all = replResult(c, "asm undo all");
    CHECK(has(all, "Undone: E061-E062 (2 bytes)") && has(all, "Undone: E060 (1 byte)"));
    CHECK(all.find("E061-E062") < all.find("Undone: E060"));   // newest first
    CHECK_EQ(byteAt(c, "0xE060"), e060);
    CHECK_EQ(byteAt(c, "0xE061"), e061);

    // Running: refused.
    c.request("continue");
    CHECK(has(replRefusal(c, "asm 0xE060 nopw"), "running"));
}

// A write over a listing line's bytes makes that line stale (no code: a
// breakpoint there goes to the next line), the rest of the listing stays.
TEST(dap1403_asm_over_a_listing_line_makes_it_stale) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Fixture fx;
    CHECK(fx.started());
    Client c(fx);
    CHECK(atEntry(c));
    CHECK(!replResult(c, "asm SUB incb").empty());   // line 23
    const Value bps = c.breakpoints("dapdemo.asm", {23});
    const Value* list = bps.find("breakpoints");
    CHECK(list && list->elements() && calcu::sessions::intOf(list->elements()->front(), "line") == 24);
    CHECK_EQ(c.top().line, 8);   // the listing still gives the PC's line
    // Undone: the line has code again.
    CHECK(!replResult(c, "asm undo").empty());
    const Value again = c.breakpoints("dapdemo.asm", {23});
    const Value* list2 = again.find("breakpoints");
    CHECK(list2 && list2->elements() && calcu::sessions::intOf(list2->elements()->front(), "line") == 23);
}
