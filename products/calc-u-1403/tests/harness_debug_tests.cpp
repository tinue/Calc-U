// The debugger's harness commands on the PC-1403H with its real ROMs: a
// breakpoint at ALL RESET (4262 in bank 0A, PC1403-BANK0A.asm L4262) that
// ENTER at MEMORY ALL CLEAR O.K.? reaches, peek there, resume; the profile
// of the cold boot by bank; a log watch on the BASIC pointers ALL RESET
// writes. Skipped without roms/.

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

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
    CHECK(has(r.line("targets"), ", banked 0x4000+16384: 4 banks from 0x08\n"));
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
    // CAL 04B4, in bank 0A as switched in and named by its latch value.
    CHECK_EQ(r.line("peek SC61860 memory 0x4262 2"), std::string("done 2\n0x4262: 0xe4\n0x4263: 0xb4\n"));
    CHECK_EQ(r.line("peek SC61860 memory 0x4262 2 bank=0x0A"), std::string("done 2\n0x4262: 0xe4\n0x4263: 0xb4\n"));
    CHECK(has(r.line("peek SC61860 memory 0x4262 1 bank=2"), "refused: The space memory has no bank 2."));
    CHECK(has(r.line("targets"), "(now 0A)"));
    // Resumed, ALL RESET ends at the prompt.
    CHECK_EQ(r.line("break off"), std::string("done\n"));
    CHECK(has(r.line("resume"), "running"));
    r.line("wait 2s");
    CHECK(has(r.line("display-text"), "\n                  0.\n"));
}

// The cold boot runs code in the ROM banks: the profile gives those addresses
// with their latch value, the mask ROM's without a bank.
TEST(harness_profile_reports_the_bank_of_banked_addresses) {
    SKIP_UNLESS(c1403::lookUpRoms("roms").ok(), "the PC-1403H ROMs are not in roms/ (roms/fetch_roms.sh)");
    Run r;
    CHECK(r.server != nullptr);
    if (!r.server) return;
    CHECK_EQ(r.line("model PC-1403H"), std::string("done\n"));
    CHECK_EQ(r.line("profile on"), std::string("done\n"));
    CHECK_EQ(r.line("cold-boot"), std::string("done\n"));
    r.line("wait 3s");
    CHECK_EQ(r.line("profile off"), std::string("done\n"));
    const std::string rep = r.line("profile report 100000");
    CHECK(has(rep, " bank=0x0a "));
    std::size_t banked = 0, plain = 0;
    for (std::size_t at = rep.find("\nSC61860 0x"); at != std::string::npos; at = rep.find("\nSC61860 0x", at + 1)) {
        const std::string address = rep.substr(at + 11, 4);
        const bool window = address >= "4000" && address < "8000";
        const bool withBank = rep.compare(at + 15, 6, " bank=") == 0;
        CHECK_EQ(withBank, window);
        if (withBank) CHECK(rep.compare(at + 21, 3, "0x0") == 0);   // 08-0B
        (window ? banked : plain)++;
    }
    CHECK(banked > 0 && plain > 0);
}

// ALL RESET sets the BASIC start pointer FF01 to 8030, the RAM base of the
// 32 KB PC-1403H + 30 (EXWD at 41FD; PC-1403-Ref PC-140x/PC-140x-System-RAM.md),
// and the end pointer FF03 (BAS_END, PC1403-BANK0A.asm L459C: EXBD at
// 45AA): a log watch on FF01-FF04 writes each write into the watch log,
// with the instruction's address, its bank and the CPU cycle, and the run
// never pauses.
TEST(harness_log_watch_records_all_reset_writes) {
    SKIP_UNLESS(c1403::lookUpRoms("roms").ok(), "the PC-1403H ROMs are not in roms/ (roms/fetch_roms.sh)");
    Run r;
    CHECK(r.server != nullptr);
    if (!r.server) return;
    CHECK_EQ(r.line("model PC-1403H"), std::string("done\n"));
    CHECK_EQ(r.line("cold-boot"), std::string("done\n"));
    r.line("wait 3s");
    CHECK(has(r.line("display-text"), "\n MEMORY ALL CLEAR O.K.?\n"));
    CHECK_EQ(r.line("watch-log reset.log"), std::string("done\n"));
    CHECK_EQ(r.line("watch SC61860 memory 0xff01 4 write log"), std::string("done 1\nwatch 1\n"));
    r.line("key-down enter");
    CHECK(!has(r.line("wait 1s"), "run state: paused"));
    r.line("key-up enter");
    r.line("wait 2s");
    CHECK(has(r.line("state run-state"), "\"paused\":false"));
    CHECK(has(r.line("display-text"), "\n                  0.\n"));
    CHECK_EQ(r.line("watch-log off"), std::string("done\n"));
    std::ifstream in(std::filesystem::path(r.server->host().setup().traceFolder()) / "reset.log");
    std::vector<std::string> lines;
    for (std::string l; std::getline(in, l);) lines.push_back(l);
    CHECK(!lines.empty() && lines[0] == "calcu-watch-log 1");
    bool start = false, end = false;
    unsigned long long last = 0;
    for (std::size_t i = 1; i < lines.size(); ++i) {
        const std::string& l = lines[i];
        const unsigned long long cycle = std::stoull(l);
        CHECK(cycle >= last);
        last = cycle;
        CHECK(has(l, " SC61860 memory 0xff0") && has(l, " w 0x"));
        start = start || has(l, " 0x41fd 0x0a SC61860 memory 0xff02 w 0x80");
        end = end || has(l, " 0x45aa 0x0a SC61860 memory 0xff03 w 0x");
    }
    CHECK(start && end);
}
