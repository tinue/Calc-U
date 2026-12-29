// `calcu` drives the Sharp machine of the default start, the PC-1500A,
// headless through the library's app session (the PC-1600 follows with the
// model switch; the product commands are tested in tests/harness/).
#include "../app/HarnessProduct.hpp"
#include "../app/Settings.hpp"
#include "parts/LibraryParts.hpp"
#include "TestHarness.hpp"
#include "harness/Run.hpp"
#include "TempFolder.hpp"
#include "TraceFileReader.hpp"
#include <algorithm>
#include <utility>
#include <vector>
#include <cstdio>
#include <memory>
#include <filesystem>
#include <fstream>
#include <memory>
#include "harness/Commands.hpp"
#include "media/SourceTreeMedia.hpp"
#include <string>

using namespace calcu::harness;

// A bundled preset, the harness `wait`
// without a duration, `expect` and `screenshot` on a PC-1600.
TEST(preset_wait_expect_screenshot_on_pc1600) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC1600-P0-B0-new.bin"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    calcu::testing::TempFolder out("calcu1600-preset-wait");
    auto product = cu1600::makeHarnessProduct();
    RunOptions o;
    o.outputFolder = out.str();
    std::string error;
    auto server = Server::start(*product, o, &error);
    CHECK(server != nullptr);
    if (!server) return;
    auto reply = [&](const std::string& l) { return server->line(l).text; };
    CHECK(reply("model PC-1600").rfind("done", 0) == 0);
    CHECK(reply("preset examples:pc1600/basic/hanoi.pc1600").rfind("done", 0) == 0);
    // `wait` returns once the program waits for the user: past the title,
    // shown during WAIT 100 delays, at the first question.
    CHECK(reply("wait").rfind("done", 0) == 0);
    CHECK(reply("expect Tower Height").rfind("done", 0) == 0);
    CHECK(reply("expect Not on the screen").rfind("refused: ", 0) == 0);
    CHECK(reply("screenshot hanoi.png").rfind("done", 0) == 0);
    CHECK(std::filesystem::exists(out.path() / "hanoi.png"));
    server->finish();
}

// The harness entry builds with SharpProductMachines (the built-in default
// of each model).
TEST(harness_starts_with_the_product_machines) {
    std::string error;
    auto run = RunSetup::make({}, cu1600::settingsDecl(), &error);
    CHECK(run != nullptr);
    if (!run) return;
    auto product = cu1600::makeHarnessProduct();
    product->prepare(*run);   // the app layer of a run: its machines
    calcu::startup::ProductMachines& m = product->libraryParts().control().product();
    for (const char* model : {"PC-1500", "PC-1500A", "PC-1600"}) {
        const calcu::startup::MachinePlan plan = m.builtInDefault(calcu::machine::ModelId{model});
        CHECK(plan.model.value == model && !plan.variant && plan.peripherals.empty());
        CHECK(m.readinessBound(calcu::machine::ModelId{model}).count() == (std::string(model) == "PC-1600" ? 27.0 : 7.0));
    }
}

TEST(harness_drives_a_sharp_machine) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC-1500_A04.ROM"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    auto product = cu1600::makeHarnessProduct();
    std::string error;
    auto server = Server::start(*product, {}, &error);
    CHECK(server != nullptr);
    if (!server) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return;
    }
    auto reply = [&](const std::string& l) { return server->line(l).text; };
    CHECK(reply("wait 2s").rfind("done 2\nticks: ", 0) == 0);
    const std::string boot = reply("display-text");
    CHECK(boot.find("NEW0?") != std::string::npos);   // a fresh RAM asks first
    CHECK(boot.find("\nnot text: 0\n") != std::string::npos);
    for (const char* k : {"cl", "n", "e", "w", "0", "enter"}) {
        CHECK_EQ(reply(std::string("key-down ") + k), std::string("done\n"));
        reply("wait 70ms");
        reply(std::string("key-up ") + k);
        reply("wait 70ms");
    }
    reply("wait 1s");
    const std::string after = reply("display-text");
    CHECK(after.find("NEW0?") == std::string::npos);
    CHECK(after.find("indicators:") != std::string::npos);
    CHECK(reply("ticks").rfind("done 2\nticks: ", 0) == 0);
    CHECK(reply("display").rfind("done 10\n", 0) == 0);   // 7 rows of dots, indicators, names, on
    server->finish();
}

// The harness switches to the PC-1600 with `model`, and reads its
// display with the PC-1600's font.
TEST(harness_drives_a_pc1600) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC1600-P0-B0-new.bin"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    auto product = cu1600::makeHarnessProduct();
    std::string error;
    auto server = Server::start(*product, {}, &error);
    CHECK(server != nullptr);
    if (!server) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return;
    }
    auto reply = [&](const std::string& l) { return server->line(l).text; };
    CHECK_EQ(reply("model PC-1600"), std::string("done\n"));
    const std::string lcd = reply("display-text");
    CHECK(lcd.rfind("done ", 0) == 0);
    CHECK(lcd.find(">") != std::string::npos);   // the PC-1600's prompt, read with its font
    CHECK(lcd.find("\nnot text: 0\n") != std::string::npos);
    CHECK(reply("capabilities").find("place host-drive empty\n") != std::string::npos);   // a PC-1600 place
    const auto* m = server->host().session().context().machine();
    CHECK(m && m->model().value == "PC-1600");
    server->finish();
}

TEST(harness_variant_switch_old) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC1600-P0-B0-old.bin"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    auto product = cu1600::makeHarnessProduct();
    std::string error;
    auto server = Server::start(*product, {}, &error);
    CHECK(server != nullptr);
    if (!server) return;
    auto reply = [&](const std::string& l) { return server->line(l).text; };
    CHECK_EQ(reply("model PC-1600"), std::string("done\n"));
    CHECK_EQ(reply("variant old"), std::string("done\n"));   // any case
    const auto* m = server->host().session().context().machine();
    CHECK(m && m->model().value == "PC-1600" && m->variant() && m->variant()->value == "Old");
    CHECK(reply("display-text").find(">") != std::string::npos);
    CHECK_EQ(reply("variant Old"), std::string("done\n"));   // the running variant: nothing to do
    server->finish();
}

// The harness's paper
// commands on the CE-150 of a PC-1500A.
namespace {
struct PaperHarness {
    std::unique_ptr<HarnessProduct> product = cu1600::makeHarnessProduct();
    std::unique_ptr<Server> server;
    PaperHarness() {
        std::string error;
        server = Server::start(*product, {}, &error);
        if (!server) std::fprintf(stderr, "%s\n", error.c_str());
    }
    std::string reply(const std::string& l) { return server->line(l).text; }
    // Clears the fresh RAM's NEW0? question, plugs the CE-150 in and prints.
    void printOnCe150(const std::string& line) {
        reply("key cl");
        reply("type NEW0");
        reply("wait 1s");
        reply("attach printer CE-150");
        reply("type " + line);
        reply("wait 3s");
    }
};
} // namespace

TEST(harness_paper_marks_of_the_ce150) {
    SKIP_UNLESS(std::filesystem::exists("roms/CE-150.ROM"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    PaperHarness h;
    CHECK(h.server != nullptr);
    if (!h.server) return;
    h.printOnCe150("LPRINT 123");
    const std::string marks = h.reply("paper marks CE-150");
    CHECK(marks.rfind("done ", 0) == 0);
    CHECK(marks.find("\nreach ") != std::string::npos);
    CHECK(marks.find("\nstroke ") != std::string::npos);
    CHECK_EQ(h.reply("paper text CE-150"), std::string("refused: The CE-150 has no text layer.\n"));
    h.server->finish();
}

TEST(harness_cut_paper_and_png) {
    SKIP_UNLESS(std::filesystem::exists("roms/CE-150.ROM"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    calcu::testing::TempFolder t("calcu-1600-paper-png");
    PaperHarness h;
    CHECK(h.server != nullptr);
    if (!h.server) return;
    h.printOnCe150("LPRINT 1");
    const std::string png = (t.path() / "ce150.png").string();
    CHECK_EQ(h.reply("paper png " + png), std::string("done\n"));
    CHECK(std::filesystem::exists(png) && std::filesystem::file_size(png) > 100);
    CHECK_EQ(h.reply("cut-paper"), std::string("done\n"));
    CHECK_EQ(h.reply("paper png " + png), std::string("refused: The paper is empty.\n"));
    h.server->finish();
}

// The harness's run
// control and memory commands on the Sharp targets.
TEST(harness_pause_step_resume) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC1600-P0-B0-new.bin"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    PaperHarness h;
    CHECK(h.server != nullptr);
    if (!h.server) return;
    CHECK_EQ(h.reply("model PC-1600"), std::string("done\n"));
    CHECK(h.reply("pause").find("paused, owner cpu, reason pause, target SC7852") != std::string::npos);
    const std::string t0 = h.reply("ticks");
    h.reply("wait 100ms");
    CHECK_EQ(h.reply("ticks"), t0);   // paused: no emulated time passes
    CHECK(h.reply("step { level: cpu, count: 3 }").find("reason step") != std::string::npos);
    CHECK(h.reply("step-over").find("reason step") != std::string::npos);
    CHECK(h.reply("resume").find("running") != std::string::npos);
    h.reply("wait 100ms");
    CHECK(h.reply("ticks") != t0);
    h.server->finish();
}

TEST(harness_breakpoint_and_watch) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC-1500_A04.ROM"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    PaperHarness h;
    CHECK(h.server != nullptr);
    if (!h.server) return;
    h.reply("wait 1s");
    // The PC-1500A's ROM goes through its keyboard scan all the time.
    const std::string hist = h.reply("pause");
    CHECK(hist.find("paused") != std::string::npos);
    const std::string regs = h.reply("registers");
    const std::size_t at = regs.find("P = 0x");
    CHECK(at != std::string::npos);
    const std::string pc = regs.substr(at + 4, 6);
    CHECK(h.reply("break LH5801 " + pc).rfind("done", 0) == 0);
    CHECK(h.reply("resume").find("running") != std::string::npos);
    h.reply("wait 1s");
    CHECK(h.reply("state run-state").find("breakpoint") != std::string::npos);
    CHECK(h.reply("break off").rfind("done", 0) == 0);
    // A write watch on the RAM the ROM keeps writing while idle.
    CHECK(h.reply("watch LH5801 me0 0x7600 0x600 write").rfind("done", 0) == 0);
    CHECK(h.reply("resume").find("running") != std::string::npos);
    h.reply("wait 1s");
    CHECK(h.reply("state run-state").find("watch") != std::string::npos);
    CHECK(h.reply("watch off").rfind("done", 0) == 0);
    h.server->finish();
}

// The same watch in mode log: the ROM runs on, each write a line of the
// watch log with the value and the writing instruction in the ROM (C000-FFFF).
TEST(harness_log_watch_on_pc1500a) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC-1500_A04.ROM"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    PaperHarness h;
    CHECK(h.server != nullptr);
    if (!h.server) return;
    h.reply("wait 1s");
    CHECK(h.reply("watch-log idle.log") == "done\n");
    CHECK(h.reply("watch LH5801 me0 0x7600 0x600 write log").rfind("done", 0) == 0);
    h.reply("wait 1s");
    CHECK(h.reply("state run-state").find("\"paused\":false") != std::string::npos);
    CHECK(h.reply("watch-log off") == "done\n");
    std::ifstream in(std::filesystem::path(h.server->host().setup().traceFolder()) / "idle.log");
    std::string header, line;
    std::getline(in, header);
    CHECK_EQ(header, std::string("calcu-watch-log 1"));
    int n = 0;
    while (std::getline(in, line)) {
        ++n;
        // No cycle, no bank: "- 0x<pc> - LH5801 me0 0x<address> w 0x<value>".
        CHECK(line.rfind("- 0x", 0) == 0 && line.find(" - LH5801 me0 0x7") == 8 && line.find(" w 0x") == 28);
        CHECK(line.substr(4, 2) >= "c0");
    }
    CHECK(n > 0);
    h.server->finish();
}

TEST(harness_peek_bank_and_vbank) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC1600-P0-B0-new.bin"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    PaperHarness h;
    CHECK(h.server != nullptr);
    if (!h.server) return;
    CHECK_EQ(h.reply("model PC-1600"), std::string("done\n"));
    CHECK(h.reply("peek SC7852 memory 0x8000 2 bank=6").rfind("done 2\n0x8000: 0x", 0) == 0);
    CHECK(h.reply("peek SC7852 io-written 0x31").rfind("done 1\n0x31: 0x", 0) == 0);
    CHECK(h.reply("peek SC7852 io 0x31").rfind("done 1\n0x31: 0x", 0) == 0);
    CHECK(h.reply("peek LH5803 me1-written 0x0000").find("none") != std::string::npos);
    CHECK(h.reply("peek SC7852 memory 0x8000 1 bank=2 vbank=1").rfind("done 1", 0) == 0);
    h.server->finish();
}

// Page B's bank 3 is two ROM halves, banks 3a (P1-B3) and 3b (P1-B3B):
// peek and break name them, a plain 3 there is refused with both names,
// and a breakpoint only while 3b never stops the idle machine in 3a.
TEST(harness_page_b_banks_3a_3b) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC1600-P1-B3B-new.bin"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    PaperHarness h;
    CHECK(h.server != nullptr);
    if (!h.server) return;
    CHECK_EQ(h.reply("model PC-1600"), std::string("done\n"));
    auto first = [](const char* file) {
        std::ifstream in(std::string("roms/") + file, std::ios::binary);
        char hex[8];
        std::snprintf(hex, sizeof hex, "0x%02x", static_cast<unsigned>(static_cast<unsigned char>(in.get())));
        return std::string(hex);
    };
    CHECK(h.reply("peek SC7852 memory 0x4000 bank=3a").find("0x4000: " + first("PC1600-P1-B3-new.bin")) != std::string::npos);
    CHECK(h.reply("peek SC7852 memory 0x4000 bank=3b").find("0x4000: " + first("PC1600-P1-B3B-new.bin")) != std::string::npos);
    const std::string plain = h.reply("peek SC7852 memory 0x4000 bank=3");
    CHECK(plain.rfind("refused", 0) == 0 && plain.find("3a or 3b") != std::string::npos);
    CHECK(h.reply("peek SC7852 memory 0x4000 bank=3 vbank=1").rfind("refused", 0) == 0);
    CHECK(h.reply("peek SC7852 memory 0x8000 bank=3a").rfind("refused", 0) == 0);
    CHECK(h.reply("targets").find("banked 0x4000+16384: 8 banks, named 3a 3b") != std::string::npos);

    // An address of P1-B3 the idle machine runs: paused there with 3a in.
    h.reply("wait 1s");
    std::string pc;
    for (int i = 0; i < 400 && pc.empty(); ++i) {
        h.reply("pause");
        const std::string regs = h.reply("registers SC7852");
        const std::size_t at = regs.find("PC = 0x");
        if (at != std::string::npos && regs[at + 7] >= '4' && regs[at + 7] <= '7' &&
            h.reply("targets").find("qualifier bank: 0 1 2 3 3a 3b 4 5 6 7 (now 3a)") != std::string::npos)
            pc = regs.substr(at + 5, 6);
        h.reply("resume");
        h.reply("wait 3ms");
    }
    CHECK(!pc.empty());
    if (pc.empty()) return;
    const std::string refused = h.reply("break SC7852 " + pc + " bank=3");
    CHECK(refused.rfind("refused", 0) == 0 && refused.find("3a") != std::string::npos && refused.find("3b") != std::string::npos);
    CHECK(h.reply("break SC7852 " + pc + " bank=3b").rfind("done", 0) == 0);
    h.reply("wait 1s");
    const std::string state = h.reply("state run-state");
    // It stops there only while 3b is in.
    if (state.find("breakpoint") != std::string::npos) CHECK(h.reply("targets").find("(now 3b)") != std::string::npos);
    CHECK(h.reply("break off").rfind("done", 0) == 0);
    h.reply("resume");
    CHECK(h.reply("break SC7852 " + pc + " bank=3a").rfind("done", 0) == 0);
    h.reply("wait 1s");
    CHECK(h.reply("state run-state").find("breakpoint") != std::string::npos);
    CHECK(h.reply("targets").find("(now 3a)") != std::string::npos);
    CHECK(h.reply("break off").rfind("done", 0) == 0);
    h.server->finish();
}

// A program in RAM (D000) switches page B to its banks 3a, 3b and 0 and
// page C to Slot 2's bank 2 with vertical bank 5, and jumps into the page
// after each switch, stepped one instruction past the jump: the trace's
// frames, the profile, the coverage and the watch log name the banks the
// instructions ran in, 3a and 3b apart.
TEST(harness_trace_profile_coverage_watch_log_name_pc1600_banks) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC1600-P1-B3B-new.bin"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    PaperHarness h;
    CHECK(h.server != nullptr);
    if (!h.server) return;
    CHECK_EQ(h.reply("model PC-1600"), std::string("done\n"));
    h.reply("wait 2s");
    h.reply("pause");
    CHECK(h.reply("poke SC7852 memory 0xD000 "
                  "0xF3 0x3E 0x06 0xD3 0x31 0x3E 0x05 0xD3 0x3D 0xC3 0x00 0x40 "   // D000 DI; 31H, 3DH: 3a; JP 4000H
                  "0x3E 0x06 0xD3 0x31 0x3E 0x01 0xD3 0x3D 0xC3 0x00 0x40 "        // D00C 31H, 3DH: 3b; JP 4000H
                  "0x3E 0x00 0xD3 0x31 0xC3 0x00 0x40 "                            // D017 31H: bank 0; JP 4000H
                  "0x3E 0x20 0xD3 0x31 0x3E 0x05 0xD3 0x28 "                       // D01E 31H: page C bank 2; 28H: 5
                  "0x32 0x00 0xD1 0xC3 0x00 0x80")                                 // D026 LD (D100H),A; JP 8000H
              .rfind("done", 0) == 0);
    // The idle ROM waits halted for its interrupt: the program starts from
    // the handler's return, interrupts off after its DI.
    CHECK_EQ(h.reply("set-register SC7852 PC 0xD000"), std::string("done\n"));
    CHECK(h.reply("break SC7852 0xD001").rfind("done", 0) == 0);
    h.reply("resume");
    h.reply("wait 1s");
    CHECK(h.reply("state run-state").find("breakpoint") != std::string::npos);
    CHECK(h.reply("break off").rfind("done", 0) == 0);
    CHECK_EQ(h.reply("watch-log w.log"), std::string("done\n"));
    CHECK(h.reply("watch SC7852 memory 0xD100 1 write log").rfind("done", 0) == 0);
    CHECK_EQ(h.reply("profile on"), std::string("done\n"));
    CHECK_EQ(h.reply("coverage on"), std::string("done\n"));
    CHECK_EQ(h.reply("trace t.bin"), std::string("done\n"));
    CHECK(h.reply("step 6").rfind("done", 0) == 0);
    for (const auto& [pc, steps] : {std::pair<const char*, int>{"0xD00C", 6}, {"0xD017", 4}, {"0xD01E", 7}}) {
        CHECK_EQ(h.reply(std::string("set-register SC7852 PC ") + pc), std::string("done\n"));
        CHECK(h.reply("step " + std::to_string(steps)).rfind("done", 0) == 0);
    }
    CHECK_EQ(h.reply("trace off"), std::string("done\n"));
    CHECK_EQ(h.reply("watch-log off"), std::string("done\n"));
    CHECK(h.reply("coverage save c.cov").rfind("done", 0) == 0);
    const std::string report = h.reply("profile report 100");
    for (const char* line : {"SC7852 0x4000 bank=3a 1\n", "SC7852 0x4000 bank=3b 1\n", "SC7852 0x4000 bank=0x00 1\n",
                             "SC7852 0x8000 bank=0x02 vbank=0x05 1\n", "SC7852 0xd001 bank=0x00 1\n"})
        CHECK(report.find(line) != std::string::npos);

    const std::filesystem::path folder = h.server->host().setup().traceFolder();
    auto lines = [](const std::filesystem::path& file) {
        std::ifstream in(file);
        std::vector<std::string> out;
        for (std::string l; std::getline(in, l);) out.push_back(l);
        return out;
    };
    auto has = [](const std::vector<std::string>& v, const std::string& l) {
        return std::find(v.begin(), v.end(), l) != v.end();
    };
    const auto coverage = lines(folder / "c.cov");
    for (const char* line : {"SC7852 memory 3a 0x4000 1 0 0", "SC7852 memory 3b 0x4000 1 0 0",
                             "SC7852 memory 0x00 0x4000 1 0 0", "SC7852 memory 0x02/0x05 0x8000 1 0 0",
                             "SC7852 memory 0x00 0xd026 1 0 0"})
        CHECK(has(coverage, line));
    const auto log = lines(folder / "w.log");
    CHECK(has(log, "- 0xd026 0x00 SC7852 memory 0xd100 w 0x05"));

    const tracetest::TraceSummary t = tracetest::readTrace((folder / "t.bin").string());
    CHECK(t.headerOk && t.allZ80Payloads32);
    std::vector<std::string> at4000;   // 31H 3DH 28H of each frame at 4000 and 8000, in order
    for (const tracetest::Z80Banks& f : t.z80) {
        if (f.pc != 0x4000 && f.pc != 0x8000) continue;
        char b[16];
        std::snprintf(b, sizeof b, "%02X %X %02X", f.port31, f.port3d, f.port28);
        at4000.push_back(b);
    }
    CHECK(at4000 == (std::vector<std::string>{"06 5 00", "06 1 00", "00 1 00", "20 1 05"}));
    h.server->finish();
}

// A poke on io is the SC7852's OUT: OUT (58H),3EH switches IC2's display
// off, and `display` shows it at once, without a wait.
TEST(harness_poke_io_is_an_out) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC1600-P0-B0-new.bin"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    PaperHarness h;
    CHECK(h.server != nullptr);
    if (!h.server) return;
    CHECK_EQ(h.reply("model PC-1600"), std::string("done\n"));
    h.reply("wait");
    CHECK_EQ(h.reply("poke SC7852 io 0x58 0x3E"), std::string("done\n"));
    const std::string d = h.reply("display");
    CHECK(d.find("\non: true\nparts: IC2 off, IC3 on\n") != std::string::npos);
    CHECK_EQ(h.reply("peek SC7852 io-written 0x58"), std::string("done 1\n0x58: 0x3e\n"));
    CHECK(h.reply("poke SC7852 io-written 0x58 0x3F").rfind("refused: ", 0) == 0);
    h.server->finish();
}

// ---- The loaders under `c1600` ----

namespace {

std::unique_ptr<Server> loaderServer(std::unique_ptr<HarnessProduct>& product) {
    product = cu1600::makeHarnessProduct();
    std::string error;
    return Server::start(*product, {}, &error);
}

std::string scratch(const char* name, const std::string& bytes) {
    const std::filesystem::path p = std::filesystem::temp_directory_path() / name;
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << bytes;
    return p.generic_string();
}

} // namespace

TEST(loader_server_file_kind) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC-1500_A04.ROM"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    std::unique_ptr<HarnessProduct> product;
    auto server = loaderServer(product);
    CHECK(server != nullptr);
    if (!server) return;
    const std::string bbin = server->line("program-kind tests/fixtures/basic/lissajou-1500.bbin").text;
    CHECK(bbin.find("kind: basic-pc1500\n") != std::string::npos && bbin.find("name: LISSAJOU-1500\n") != std::string::npos);
    const std::string wav = server->line("program-kind tests/fixtures/tape/pc1500_tape.wav").text;
    CHECK(wav.find("file 1: TAPEFIX") != std::string::npos);
    std::string ce158("\x01\x42" "COM", 5);
    ce158 += std::string(16, '\0');
    ce158 += std::string("\x7C\x01\x00\x01\x7C\x01\x9A\x9A", 8);
    const std::string code = scratch("loader_code.bin", ce158);
    const std::string k = server->line("program-kind " + code).text;
    CHECK(k.find("kind: code-lh5801\n") != std::string::npos && k.find("load: &7C01\n") != std::string::npos &&
          k.find("start: &7C01\n") != std::string::npos);
    CHECK(server->line("program-kind /no/such/file").text.rfind("refused: ", 0) == 0);
    server->finish();
}

TEST(load_basic_with_n) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC-1500_A04.ROM"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    std::unique_ptr<HarnessProduct> product;
    auto server = loaderServer(product);
    if (!server) return;
    server->line("key cl");
    server->line("type NEW0");
    server->line("wait 1s");
    CHECK_EQ(server->line("load-basic tests/fixtures/tape/pc1500_tape.wav 1").text, std::string("done\n"));
    CHECK_EQ(server->line("load-basic tests/fixtures/basic/lissajou-1500.bas").text, std::string("done\n"));
    CHECK(server->line("load-basic tests/fixtures/tape/pc1500_tape.wav 2").text.rfind("refused: ", 0) == 0);
    server->finish();
}

// `load-code` of an assembly source: its loadable file (a PC-1600 file
// with the address to start at), with the include beside it.
TEST(load_code_assembly_source) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC1600-P0-B0-new.bin"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    std::unique_ptr<HarnessProduct> product;
    auto server = loaderServer(product);
    if (!server) return;
    CHECK_EQ(server->line("model PC-1600").text, std::string("done\n"));
    scratch("loader_asm.inc", "AT = 0xC100\n");
    const std::string src =
        scratch("loader_asm.asm", ".cpu z80\n.machine pc1600\n.include \"loader_asm.inc\"\n.org AT\n.entry start\nstart:  ret\n");
    const std::string r = server->line("load-code " + src).text;
    CHECK(r.find("range: &C100-&C100\n") != std::string::npos && r.find("start: CALL &C100\n") != std::string::npos);
    const std::string bad = scratch("loader_bad.asm", ".cpu z80\n.machine pc1600\n.org 0xC100\n        foo\n");
    CHECK(server->line("load-code " + bad).text.rfind("refused: loader_bad.asm does not assemble: ", 0) == 0);
    server->finish();
}

// A preset's `program:` names an assembly source: assembled with the
// include beside it, loaded, and started by its `.entry`; one that does not
// assemble fails the preset's check at its line.
TEST(preset_program_assembly_source) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC1600-P0-B0-new.bin"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    std::unique_ptr<HarnessProduct> product;
    auto server = loaderServer(product);
    if (!server) return;
    scratch("preset_asm.inc", "AT = 0xC100\n");
    scratch("preset_asm.asm", ".cpu z80\n.machine pc1600\n.include \"preset_asm.inc\"\n.org AT\n.entry start\nstart:  ret\n");
    const std::string preset =
        scratch("preset_asm.pc1600", "format-version: 2\nmodel: PC-1600\nprogram: { file: preset_asm.asm }\n");
    CHECK(server->line("check-preset " + preset).text.find("ok ") != std::string::npos);
    CHECK_EQ(server->line("log-level info").text, std::string("done\n"));
    CHECK(server->line("preset " + preset).text.rfind("done", 0) == 0);
    const std::string log = server->line("state log").text;
    CHECK(log.find("program: Loaded 1 bytes at &C100") != std::string::npos &&
          log.find("program: started with CALL &C100") != std::string::npos);
    scratch("preset_bad.asm", ".cpu z80\n.machine pc1600\n.org 0xC100\n        foo\n");
    const std::string bad =
        scratch("preset_bad.pc1600", "format-version: 2\nmodel: PC-1600\nprogram: { file: preset_bad.asm }\n");
    CHECK(server->line("check-preset " + bad).text.find("line 3: program: preset_bad.asm does not assemble: ") !=
          std::string::npos);
    server->finish();
}

TEST(load_code_options_and_run) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC1600-P0-B0-new.bin"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    std::unique_ptr<HarnessProduct> product;
    auto server = loaderServer(product);
    if (!server) return;
    CHECK_EQ(server->line("model PC-1600").text, std::string("done\n"));
    const std::string raw = scratch("loader_raw.bin", std::string("\xC9\xC9\xC9\xC9", 4));
    CHECK(server->line("load-code " + raw).text.find("needs an address") != std::string::npos);
    const std::string r = server->line("load-code " + raw + " address=C100 length=2").text;
    CHECK(r.find("range: &C100-&C101\n") != std::string::npos && r.find("area: S0\n") != std::string::npos &&
          r.find("bank: 0\n") != std::string::npos && r.find("new: NEW \"S0:\",&102\n") != std::string::npos &&
          r.find("start: \n") != std::string::npos &&
          r.find("start-note: The first byte is at &C100, maybe CALL &C100 does work.\n") != std::string::npos &&
          r.find("started: no\n") != std::string::npos);
    CHECK(server->line("load-code " + raw + " address=&4000 cpu=lh5803").text.find("refused: ") == std::string::npos);
    CHECK(server->line("load-code " + raw + " address=&F800").text.find("warning: ") != std::string::npos);
    CHECK(server->line("load-code " + raw + " cpu=6502").text.rfind("refused: ", 0) == 0);
    // `run` with a header that names an address to start at.
    const std::string hdr = scratch("loader_hdr.bin",
                                    std::string("\xFF\x10\x00\x00\x10\x01\x00\x00\x00\xC1\x00\x00\xC1\x00\x00\x0F\xC9", 17));
    const std::string run = server->line("load-code " + hdr + " run").text;
    CHECK(run.find("started: yes\n") != std::string::npos);
    CHECK(server->line("display-text").text.find("CALL &C100") != std::string::npos);
    // A header start of &FFFF names none: nothing is proposed, nothing typed.
    const std::string none = scratch("loader_hdr_none.bin",
                                     std::string("\xFF\x10\x00\x00\x10\x01\x00\x00\x00\xC2\x00\xFF\xFF\x00\x00\x0F\xC9", 17));
    const std::string noRun = server->line("load-code " + none + " run").text;
    CHECK(noRun.find("start: \n") != std::string::npos && noRun.find("started: no\n") != std::string::npos);
    CHECK(server->line("display-text").text.find("CALL &C200") == std::string::npos);
    server->finish();
}

// ---- `open` in the harness loads at once ----

TEST(harness_open_loads_first_wav_file) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC-1500_A04.ROM"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    std::unique_ptr<HarnessProduct> product;
    auto server = loaderServer(product);
    if (!server) return;
    server->line("key cl");
    server->line("type NEW0");
    server->line("wait 1s");
    const std::string r = server->line("open tests/fixtures/tape/pc1500_tape.wav").text;
    CHECK_EQ(r, std::string("done 1\nfile-kind pc1500_tape.wav basic-program\n"));
    server->finish();
}

TEST(harness_open_refuses_headerless) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC-1500_A04.ROM"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    std::unique_ptr<HarnessProduct> product;
    auto server = loaderServer(product);
    if (!server) return;
    static const char kBlock[] = "\x21\x00\x80\x06\x10\x7E\xFE\x20\x28\x01\x23\x10\xF8\xCD\x00\x10\xC9";
    std::string code;
    for (int i = 0; i < 8; i++) code += std::string(kBlock, 17);
    const std::string bin = scratch("open_headerless.bin", code);
    const std::string r = server->line("open " + bin).text;
    CHECK(r.rfind("refused: open_headerless.bin: ", 0) == 0 && r.find("needs an address") != std::string::npos);
    // `.rom` is no machine-code name.
    const std::string rom = scratch("open_headerless.rom", code);
    CHECK_EQ(server->line("open " + rom).text, std::string("refused: Calc-U-1600 cannot open open_headerless.rom.\n"));
    server->finish();
}

TEST(harness_open_preset_bas_and_headered_bin) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC-1500_A04.ROM"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    std::unique_ptr<HarnessProduct> product;
    auto server = loaderServer(product);
    if (!server) return;
    server->line("key cl");
    server->line("type NEW0");
    server->line("wait 1s");
    CHECK_EQ(server->line("open tests/fixtures/basic/lissajou-1500.bas").text,
             std::string("done 1\nfile-kind lissajou-1500.bas basic-program\n"));
    std::string ce158("\x01\x42" "COM", 5);
    ce158 += std::string(16, '\0');
    ce158 += std::string("\x7C\x01\x00\x01\x7C\x01\x9A\x9A", 8);
    const std::string code = scratch("open_code.bin", ce158);
    CHECK_EQ(server->line("open " + code).text, std::string("done 1\nfile-kind open_code.bin machine-code-program\n"));
    CHECK_EQ(server->line("open examples/pc1500/startup/default-pc1500.pc1500").text,
             std::string("done 1\npreset default-pc1500.pc1500\n"));
    server->finish();
}

// `state control-state` in the
// harness has the paper panel owned by the plotter and the product entries.
TEST(harness_state_control_state_has_paper_panel_and_product_entries) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC-1500_A04.ROM"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    auto product = cu1600::makeHarnessProduct();
    std::string error;
    auto server = Server::start(*product, {}, &error);
    CHECK(server != nullptr);
    if (!server) return;
    CHECK(server->line("attach printer CE-150").text.rfind("done", 0) == 0);
    const std::string s = server->line("state control-state").text;
    CHECK(s.find("\"panels\":[{\"kind\":\"paper\",\"owner\":{\"place\":\"printer\",\"peripheral\":\"CE-150\"") != std::string::npos);
    CHECK(s.find("c1600.ce158-printer-panel") != std::string::npos);
    if (s.find("c1600.ce158-printer-panel") == std::string::npos) std::fprintf(stderr, "%s\n", s.c_str());
    server->finish();
}

// `about`: the product, its version and the preset format, and the ROM
// files of the machine as built (the model's in its variant, a plugged
// peripheral's) with the MD5s of their bytes, the known dumps'.
TEST(harness_about_names_the_roms_of_the_machine) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC1600-P0-B0-new.bin"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    auto product = cu1600::makeHarnessProduct();
    std::string error;
    auto server = Server::start(*product, {}, &error);
    CHECK(server != nullptr);
    if (!server) return;
    auto reply = [&](const std::string& l) { return server->line(l).text; };
    const std::string about = reply("about");
    CHECK(about.rfind("done 6\nproduct: Calc-U-1600 (c1600)\nversion: ", 0) == 0);
    CHECK(about.find("\nharness version: 1.1\npreset format: 2\nmodel: PC-1500A:A04\n"
                     "rom PC-1500_A04.ROM 8ebec8b0ef358645df14807c31df7d06 PC-1500A\n") != std::string::npos);
    CHECK_EQ(reply("attach printer CE-150"), std::string("done\n"));
    CHECK(reply("about").find("\nrom CE-150.ROM ") != std::string::npos);
    server->finish();
}

// One root for the bundled files: the app's data folder as the Qt app
// carries them (ROMs, module definitions and the host drive's ROM at its
// top, examples/, floppies/, cassettes/, devices/) gives the run of the source
// tree's folders.
TEST(harness_runs_on_an_app_data_folder) {
    SKIP_UNLESS(std::filesystem::exists("roms/PC1600-P0-B0-new.bin"), "the ROMs are not fetched (roms/fetch_roms.sh)");
    namespace fs = std::filesystem;
    calcu::testing::TempFolder data("calcu1600-app-data");
    for (const char* folder : {"roms", "frontends/qt6/resources/cards", "firmware/pc1600-hostdrive"})
        for (const auto& f : fs::directory_iterator(folder)) {
            const std::string ext = f.path().extension().string();
            if (ext == ".ROM" || ext == ".bin" || ext == ".yaml") fs::copy_file(f.path(), data.path() / f.path().filename());
        }
    fs::copy("examples", data.path() / "examples", fs::copy_options::recursive);
    fs::copy(CALCU1600_DEVICES_DIR, data.path() / "devices");
    CHECK(calcu::media::copySourceTreeMedia(data.path()));
    RunOptions o;
    o.json = true;
    RunOptions inApp = o;
    inApp.appData = data.str();
    auto tree = cu1600::makeHarnessProduct(), app = cu1600::makeHarnessProduct();
    std::string error;
    auto fromTree = Server::start(*tree, o, &error);
    auto fromApp = Server::start(*app, inApp, &error);
    CHECK(fromTree && fromApp);
    if (!fromTree || !fromApp) return;
    for (const char* line : {"about", "preset-list", "media", "model PC-1600", "attach slot-1 CE-1600M", "about"})
        CHECK_EQ(fromApp->line(line).text, fromTree->line(line).text);
    fromTree->finish();
    fromApp->finish();
}
