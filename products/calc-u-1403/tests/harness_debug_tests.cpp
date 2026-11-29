// The debugger's harness commands on the PC-1403H with its real ROMs: a
// breakpoint at ALL RESET (4262 in bank 0A, PC1403-BANK0A.asm L4262) that
// ENTER at MEMORY ALL CLEAR O.K.? reaches, peek there, resume. Skipped
// without roms/.

#include <memory>
#include <string>

#include "HarnessProduct.hpp"
#include "Product1403.hpp"
#include "TestHarness.hpp"
#include "harness/Run.hpp"

namespace {

struct Run {
    std::unique_ptr<calcu::harness::HarnessProduct> product = c1403::makeHarnessProduct();
    std::unique_ptr<calcu::harness::Server> server;
    std::string error;
    Run() { server = calcu::harness::Server::start(*product, {}, &error); }
    ~Run() {
        if (server) server->finish();
    }
    std::string line(const std::string& l) { return server->line(l).text; }
};

bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

} // namespace

TEST(harness_breaks_at_all_reset_in_bank_0a) {
    SKIP_UNLESS(c1403::lookUpRoms("roms").ok(), "the PC-1403H ROMs are not in roms/ (roms/fetch_roms.sh)");
    Run r;
    CHECK(r.server != nullptr);
    if (!r.server) return;
    CHECK_EQ(r.line("model PC-1403H"), std::string("done\n"));
    CHECK_EQ(r.line("cold-boot"), std::string("done\n"));
    CHECK(has(r.line("targets"), "\n  qualifier bank: 08 09 0A 0B (now "));
    CHECK_EQ(r.line("break SC61860 0x4262 bank=0A"), std::string("done 1\nbreakpoint 1\n"));
    CHECK(has(r.line("break SC61860 0x4262 bank=0C"), "refused: "));
    CHECK_EQ(r.line("break SC61860 0x4262 bank=0B"), std::string("done 1\nbreakpoint 2\n"));   // never hit
    r.line("wait 3s");
    CHECK(has(r.line("display-text"), "\n MEMORY ALL CLEAR O.K.?\n"));
    // ENTER: the ROM goes on to ALL RESET and stops there, before it.
    r.line("key-down enter");
    CHECK(has(r.line("wait 1s"), "\nrun state: paused, owner cpu, reason breakpoint\n"));
    r.line("key-up enter");
    CHECK(has(r.line("state run-state"), "\"reason\":\"breakpoint\",\"target\":\"SC61860\",\"hits\":[{\"id\":1,\"setter\":\"harness\"}]"));
    CHECK(has(r.line("registers SC61860"), "\nPC = 0x4262\n"));
    CHECK_EQ(r.line("expect-register SC61860 PC 0x4262"), std::string("done\n"));
    // CAL 04B4, in bank 0A as switched in and as bank 2 of the window.
    CHECK_EQ(r.line("peek SC61860 memory 0x4262 2"), std::string("done 2\n0x4262: 0xe4\n0x4263: 0xb4\n"));
    CHECK_EQ(r.line("peek SC61860 memory 0x4262 2 bank=2"), std::string("done 2\n0x4262: 0xe4\n0x4263: 0xb4\n"));
    CHECK(has(r.line("targets"), "(now 0A)"));
    // Resumed, ALL RESET ends at the prompt.
    CHECK_EQ(r.line("break off"), std::string("done\n"));
    CHECK(has(r.line("resume"), "running"));
    r.line("wait 2s");
    CHECK(has(r.line("display-text"), "\n                  0.\n"));
}
