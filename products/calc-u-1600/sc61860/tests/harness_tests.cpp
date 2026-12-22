// The harness on the PC-1403H with its real ROMs: `expect` and `wait`
// through the cold boot's MEMORY ALL CLEAR O.K.?, ENTER and the prompt's
// 0. (a text the display does not show refused); `type` with the shifted
// characters (SHIFT, then the key); the debugger's commands: a
// breakpoint at ALL RESET (4262 in bank 0A, PC1403-BANK0A.asm L4262) that
// ENTER at MEMORY ALL CLEAR O.K.? reaches, peek there, resume; the profile
// of the cold boot by bank; a log watch on the BASIC pointers ALL RESET
// writes. Skipped without roms/.

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "HarnessRun1403.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "harness/Run.hpp"
#include "media/SourceTreeMedia.hpp"
#include "testing/TempFolder.hpp"

namespace {

using c1403::test::has;
using c1403::test::Run;
using c1403::test::started;

bool boot(Run& r, const std::string& model) { return c1403::test::coldBooted(r, model); }

} // namespace

TEST(harness_expect_after_cold_boot_and_enter) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!boot(r, "PC-1403H")) return;
    CHECK(r.line("wait").starts_with("done"));
    CHECK(r.line("wait").find("hour reached: no") != std::string::npos);
    CHECK_EQ(r.line("expect MEMORY ALL CLEAR O.K.?"), std::string("done\n"));
    CHECK_EQ(r.line("key enter"), std::string("done\n"));
    CHECK(r.line("wait").starts_with("done"));
    CHECK_EQ(r.line("expect 0."), std::string("done\n"));
    CHECK_EQ(r.line("not-expect MEMORY"), std::string("done\n"));
    const std::string wrong = r.line("expect MEMORY ALL CLEAR O.K.?");
    CHECK(wrong.starts_with("refused: Expected MEMORY ALL CLEAR O.K.?; the display shows "));
    CHECK(wrong.find("0.") != std::string::npos);
    CHECK_EQ(r.line("expect /^ *0\\.$/"), std::string("done\n"));
}

// The PC-1403 through the harness: its cold boot, and MEM after ALL RESET,
// 6878 bytes (OM-1403-EN p.217; PC-1403-Ref PC-140x/PC-140x-BASIC.md).
TEST(harness_pc1403_cold_boot_and_mem) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!boot(r, "PC-1403")) return;
    CHECK(r.line("wait").starts_with("done"));
    CHECK_EQ(r.line("expect MEMORY ALL CLEAR O.K.?"), std::string("done\n"));
    CHECK_EQ(r.line("key enter"), std::string("done\n"));
    CHECK(r.line("wait").starts_with("done"));
    CHECK_EQ(r.line("expect 0."), std::string("done\n"));
    CHECK_EQ(r.line("key basic"), std::string("done\n"));   // RUN mode
    CHECK(r.line("wait").starts_with("done"));
    CHECK_EQ(r.line("type MEM"), std::string("done\n"));
    CHECK(r.line("wait").starts_with("done"));
    CHECK_EQ(r.line("expect /^ *6878\\.?$/"), std::string("done\n"));
}

TEST(harness_types_the_shifted_characters) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!boot(r, "PC-1403H")) return;
    CHECK(r.line("wait").starts_with("done"));
    CHECK_EQ(r.line("key enter"), std::string("done\n"));
    CHECK(r.line("wait").starts_with("done"));
    for (const char* mode : {"RUN", "PRO"}) {
        CHECK_EQ(r.line("key basic"), std::string("done\n"));
        CHECK(r.line("wait").starts_with("done"));
        CHECK(has(r.line("display-text"), mode));
    }
    // A program line: the ROM takes PRINT only in a program.
    CHECK_EQ(r.line("type 10 PRINT \"!#$%&?@:;<>^\""), std::string("done\n"));
    CHECK(r.line("wait").starts_with("done"));
    CHECK_EQ(r.line("expect 10:PRINT \"!#$%&?@:;<>^\""), std::string("done\n"));
    CHECK_EQ(r.line("key basic"), std::string("done\n"));   // RUN mode
    CHECK(r.line("wait").starts_with("done"));
    CHECK_EQ(r.line("type RUN"), std::string("done\n"));
    CHECK(r.line("wait").starts_with("done"));
    CHECK_EQ(r.line("expect !#$%&?@:;<>^"), std::string("done\n"));
}

TEST(harness_breaks_at_all_reset_in_bank_0a) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!boot(r, "PC-1403H")) return;
    CHECK(has(r.line("targets"), "\n  qualifier bank: 0x08 0x09 0x0a 0x0b (now "));
    CHECK(has(r.line("targets"), ", banked 0x4000+16384: 4 banks from 0x08\n"));
    CHECK_EQ(r.line("break SC61860 0x4262 bank=0x0a"), std::string("done 1\nbreakpoint 1\n"));
    CHECK(has(r.line("break SC61860 0x4262 bank=0x0c"), "refused: "));
    CHECK_EQ(r.line("break SC61860 0x4262 bank=0x0b"), std::string("done 1\nbreakpoint 2\n"));   // never hit
    r.line("wait");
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
    CHECK(has(r.line("targets"), "(now 0x0a)"));
    // Resumed, ALL RESET ends at the prompt.
    CHECK_EQ(r.line("break off"), std::string("done\n"));
    CHECK(has(r.line("resume"), "running"));
    r.line("wait");
    CHECK(has(r.line("display-text"), "\n                  0.\n"));
}

// The cold boot runs code in the ROM banks: the profile gives those addresses
// with their latch value, the mask ROM's without a bank.
TEST(harness_profile_reports_the_bank_of_banked_addresses) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!started(r, "PC-1403H")) return;
    CHECK_EQ(r.line("profile on"), std::string("done\n"));
    CHECK_EQ(r.line("cold-boot"), std::string("done\n"));
    r.line("wait");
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
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!boot(r, "PC-1403H")) return;
    r.line("wait");
    CHECK(has(r.line("display-text"), "\n MEMORY ALL CLEAR O.K.?\n"));
    CHECK_EQ(r.line("watch-log reset.log"), std::string("done\n"));
    CHECK_EQ(r.line("watch SC61860 memory 0xff01 4 write log"), std::string("done 1\nwatch 1\n"));
    r.line("key-down enter");
    CHECK(!has(r.line("wait 1s"), "run state: paused"));
    r.line("key-up enter");
    r.line("wait");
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

// The coverage of the cold boot and ALL RESET with marks: ALL RESET (4262)
// ran in bank 0A, the mask ROM without a bank, and the BASIC pointers
// FF01-FF04 were written (at 41CA/41FD/45AA in bank 0A, as the log watch
// above sees). A stop watch beside the marks still pauses.
TEST(harness_coverage_of_all_reset_with_marks) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!started(r, "PC-1403H")) return;
    CHECK(has(r.line("targets"), " access-marks"));
    CHECK_EQ(r.line("coverage on marks"), std::string("done\n"));
    CHECK_EQ(r.line("cold-boot"), std::string("done\n"));
    r.line("wait");
    CHECK(has(r.line("display-text"), "\n MEMORY ALL CLEAR O.K.?\n"));
    r.line("key enter");
    r.line("wait");
    CHECK(has(r.line("display-text"), "\n                  0.\n"));
    CHECK_EQ(r.line("coverage save boot.cov"), std::string("done\n"));
    std::ifstream in(std::filesystem::path(r.server->host().setup().traceFolder()) / "boot.cov");
    std::vector<std::string> lines;
    for (std::string l; std::getline(in, l);) lines.push_back(l);
    CHECK(!lines.empty() && lines[0] == "calcu-coverage 1 Calc-U-1600 PC-1403H");
    bool allReset = false, mask = false, iram = false;
    int pointers = 0;
    for (std::size_t i = 1; i < lines.size(); ++i) {
        const std::string& l = lines[i];
        allReset = allReset || l.rfind("SC61860 memory 0x0a 0x4262 ", 0) == 0;
        if (l.rfind("SC61860 memory - 0x", 0) == 0 && l.substr(19, 4) < "2000") mask = mask || l.compare(24, 2, "0 ") != 0;
        iram = iram || (l.rfind("SC61860 iram - ", 0) == 0 && !has(l, " 0 0"));
        for (const char* p : {"0xff01", "0xff02", "0xff03", "0xff04"})
            if (l.rfind(std::string("SC61860 memory - ") + p + " ", 0) == 0 && l.substr(l.rfind(' ')) != " 0") ++pointers;
        if (l.rfind("SC61860 memory 0x", 0) == 0) {   // a bank only inside 4000-7FFF
            const char d = l.size() > 22 ? l[22] : '?';
            CHECK(d >= '4' && d <= '7');
        }
    }
    CHECK(allReset && mask && iram);
    CHECK_EQ(pointers, 4);
    // A stop watch beside the marks.
    CHECK_EQ(r.line("watch SC61860 iram 0x00 1 both"), std::string("done 1\nwatch 1\n"));
    r.line("key 1");
    CHECK(has(r.line("state run-state"), "\"reason\":\"watch\""));
    CHECK_EQ(r.line("coverage off"), std::string("done\n"));
}

// The POWER switch through the harness's `switch` (the preset step as a
// command): OFF while the ROM waits for a key powers the machine down, the
// display goes off; back at ON it wakes as with the ON key, the program in
// RAM kept and run. A switch the machine does not have is refused.
TEST(harness_power_switch_off_and_on_keeps_the_program) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!boot(r, "PC-1403H")) return;
    r.line("wait");
    r.line("key enter");
    r.line("wait");
    for (int i = 0; i < 2; ++i) {   // CAL -> RUN -> PRO
        r.line("key basic");
        r.line("wait");
    }
    CHECK(has(r.line("display-text"), "PRO"));
    CHECK_EQ(r.line("type 10 PRINT 7*6"), std::string("done\n"));
    r.line("wait");
    CHECK_EQ(r.line("switch power off"), std::string("done\n"));
    r.line("wait 1s");
    CHECK_EQ(r.line("display-text"), std::string("done 1\ndisplay off\n"));
    CHECK_EQ(r.line("switch power on"), std::string("done\n"));
    r.line("wait");
    CHECK(r.line("display-text") != std::string("done 1\ndisplay off\n"));
    CHECK(c1403::test::mode(r, "RUN"));   // the mode after the wake, then on to RUN
    CHECK_EQ(r.line("type RUN"), std::string("done\n"));
    r.line("wait");
    CHECK_EQ(r.line("expect 42"), std::string("done\n"));
    CHECK(has(r.line("switch lamp on"), "no switch lamp"));
    CHECK(has(r.line("switch power"), "on or off"));
}

// The preset step `switch:`: off, then on again, read and carried out; a
// switch the model does not have or a missing position is an error of the
// file.
TEST(harness_preset_switch_step) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder t("calcu1403-switch");
    const std::string head = "format-version: 2\nmodel: PC-1403H\nkeys:\n";
    t.write("off-on.pc1403h", head + "  - key: enter\n  - switch: power off\n  - wait: 1s\n"
                              "  - not-expect: 0.\n  - switch: POWER on\n  - wait: 1s\n  - expect: 0.\n");
    t.write("lamp.pc1403h", head + "  - switch: lamp off\n");
    t.write("half.pc1403h", head + "  - switch: power\n");
    Run r;
    if (!started(r, "PC-1403H")) return;
    CHECK_EQ(r.line("preset " + (t / "off-on.pc1403h")), std::string("done\n"));
    CHECK(has(r.line("check-preset " + (t / "lamp.pc1403h")), "line 4: switch: the PC-1403H has no switch lamp."));
    CHECK(has(r.line("check-preset " + (t / "half.pc1403h")), "line 4: switch: is a switch's name and on or off."));
}

// `--product c1403` is Calc-U-1600, started with the PC-1403H; the product
// word of a command may be either.
TEST(harness_c1403_is_an_alias) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    const auto product = cu1600::makeHarnessProduct();
    const auto aliases = product->aliases();
    CHECK(aliases.size() == 1 && aliases[0].word == "c1403" && aliases[0].startModel.value == c1403::kPc1403H);
    Run r;
    CHECK(has(r.line("about"), "\nmodel: PC-1403H\n"));
    CHECK_EQ(r.line("c1403 save-basic"), std::string("refused: usage: c1600 save-basic <file.bas|file.tap>\n"));
    CHECK_EQ(r.line("c1600 save-basic"), r.line("c1403 save-basic"));
    if (!r.done("model PC-1500A")) return;
    CHECK_EQ(r.line("c1600 save-basic x.bas"),
             std::string("refused: save-basic is not for the PC-1500A; list-basic lists its program.\n"));
}

// `about`: the product, its version and the preset format, and the ROM
// files of the machine as built with the MD5s of their bytes, which are
// the known dumps' (Models1403's, fetch_roms.sh's).
TEST(harness_about_names_the_roms_of_the_model) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!started(r, "PC-1403H")) return;
    const std::string about = r.line("about");
    CHECK(about.starts_with("done 10\nproduct: Calc-U-1600 (c1600)\nversion: "));
    CHECK(has(about, "\nharness version: 1.0\npreset format: 2\nmodel: PC-1403H\n"));
    CHECK(has(about, "\nrom PC1403-INTROM.bin ebc6b1f075881394720d70aa72043c9b PC-1403H\n"));
    CHECK(has(about, "\nrom PC1403-BANK0B.bin 2cdb5ac63c5acb01b57b750ad4a9bd25 PC-1403H\n"));
    CHECK(r.done("model PC-1401"));
    CHECK(has(r.line("about"), "\nmodel: PC-1401\nrom PC1401-CPU.bin "));
}

// One root for the bundled files: the app's data folder as the Qt app
// carries them (the ROMs and RAM cards at its top, examples/, floppies/, cassettes/)
// gives the run of the source tree's folders.
TEST(harness_runs_on_an_app_data_folder) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    namespace fs = std::filesystem;
    calcu::testing::TempFolder data("calcu1403-app-data");
    for (const auto& f : fs::directory_iterator("roms"))
        if (f.path().extension() == ".bin") fs::copy_file(f.path(), data.path() / f.path().filename());
    for (const auto& f : fs::directory_iterator(c1403::test::kCardsDir)) fs::copy_file(f.path(), data.path() / f.path().filename());
    fs::copy("examples", data.path() / "examples", fs::copy_options::recursive);
    CHECK(calcu::media::copySourceTreeMedia(data.path()));
    calcu::harness::RunOptions o;
    o.json = true;
    o.startModel = calcu::machine::ModelId{c1403::kPc1403H};
    calcu::harness::RunOptions inApp = o;
    inApp.appData = data.str();
    auto tree = cu1600::makeHarnessProduct(), app = cu1600::makeHarnessProduct();
    std::string error;
    auto fromTree = calcu::harness::Server::start(*tree, o, &error);
    auto fromApp = calcu::harness::Server::start(*app, inApp, &error);
    CHECK(fromTree && fromApp);
    if (!fromTree || !fromApp) return;
    for (const char* line : {"about", "preset-list", "media", "model PC-1401", "about", "model PC-1360", "media"})
        CHECK_EQ(fromApp->line(line).text, fromTree->line(line).text);
    fromTree->finish();
    fromApp->finish();
    // The ROMs are read from there: without one of the PC-1401's, it cannot run.
    fs::remove(data.path() / "PC1401-BASIC.bin");
    auto third = cu1600::makeHarnessProduct();
    auto lacking = calcu::harness::Server::start(*third, inApp, &error);
    CHECK(lacking != nullptr);
    if (!lacking) return;
    CHECK(lacking->line("model PC-1401").text.starts_with("{\"done\":false"));
    lacking->finish();
}

// The bundled startup presets answer MEMORY ALL CLEAR O.K.?: the calculator's
// 0. in CAL, and it takes keys.
TEST(startup_presets_end_ready) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    for (const char* model : {"PC-1403H", "PC-1403"}) {
        c1403::test::Run r;
        r.line(std::string("model ") + model);
        CHECK_EQ(r.line("preset examples:pc1403/startup/default-pc1403.pc1403"), std::string("done\n"));
        CHECK(c1403::test::has(r.line("about"), model));
        r.line("wait");   // the ROM clears the memory
        const std::string shown = r.line("display-text");
        CHECK(c1403::test::has(shown, " 0.\n"));
        CHECK(c1403::test::has(shown, "CAL"));
        CHECK(c1403::test::has(r.line("idle-state"), "takes keys: yes"));
    }
}
