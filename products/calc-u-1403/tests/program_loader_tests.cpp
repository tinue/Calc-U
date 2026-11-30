// The program loader on the real ROM, through the harness: each listing of
// tests/fixtures/pc1403/ loaded with `open` leaves the program area the ROM
// stored when its lines were typed (*.ram.bin, from FF01 to FF03 with both
// markers); the tape images load as their listings; a loaded program runs
// and LISTs; the password of an ID 71 image is stored as PASS stores it;
// CSAVE M code goes to its address and runs; a preset's `program:`, its
// listings typed in (text:, typed:) as the ROM stores them; the
// refusals. Skipped without roms/.

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "HarnessProduct.hpp"
#include "Program/ProgramLoader.hpp"
#include "Program/ProgramMemory.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "harness/Run.hpp"
#include "testing/TempFolder.hpp"

namespace {

const std::string kFixtures = "tests/fixtures/pc1403/";

struct Run {
    std::unique_ptr<calcu::harness::HarnessProduct> product = c1403::makeHarnessProduct();
    std::unique_ptr<calcu::harness::Server> server;
    std::string error;
    Run() { server = calcu::harness::Server::start(*product, {}, &error); }
    ~Run() {
        if (server) server->finish();
    }
    std::string line(const std::string& l) { return server->line(l).text; }
    bool done(const std::string& l) { return line(l).starts_with("done"); }
};

bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// Cold-booted, MEMORY ALL CLEAR answered: the prompt.
bool boot(Run& r, const std::string& model) {
    CHECK(r.server != nullptr);
    if (!r.server) return false;
    CHECK_EQ(r.line("model " + model), std::string("done\n"));
    CHECK(r.done("cold-boot"));
    CHECK(r.done("wait"));
    CHECK(r.done("key enter"));
    CHECK(r.done("wait"));
    return true;
}

std::vector<std::uint8_t> fileBytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void writeFile(const std::string& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

std::vector<std::uint8_t> peek(Run& r, unsigned address, unsigned count) {
    char cmd[64];
    std::snprintf(cmd, sizeof cmd, "peek SC61860 memory 0x%04X %u", address, count);
    const std::string reply = r.line(cmd);
    std::vector<std::uint8_t> out;
    for (std::size_t at = reply.find(": 0x"); at != std::string::npos; at = reply.find(": 0x", at + 1))
        out.push_back(static_cast<std::uint8_t>(std::stoul(reply.substr(at + 4, 2), nullptr, 16)));
    return out;
}

unsigned peek16(Run& r, unsigned address) {
    const std::vector<std::uint8_t> b = peek(r, address, 2);
    return b.size() == 2 ? b[0] | (b[1] << 8) : 0;
}

// The program area from the start to the end pointer, markers included.
std::vector<std::uint8_t> programArea(Run& r) {
    const unsigned start = peek16(r, 0xFF01), end = peek16(r, 0xFF03);
    return end >= start ? peek(r, start, end - start + 1) : std::vector<std::uint8_t>{};
}

// Into PRO (from RUN after the boot) or back.
void modeKey(Run& r) {
    CHECK(r.done("key basic"));
    CHECK(r.done("wait"));
}

} // namespace

TEST(loader_listings_store_what_the_rom_stores) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    for (const char* name : {"keywords", "abbrev", "quirks", "program"}) {
        Run r;
        if (!boot(r, "PC-1403H")) return;
        CHECK_EQ(r.line("open " + kFixtures + name + ".bas"),
                 "done 1\nfile-kind " + std::string(name) + ".bas basic-program\n");
        const std::vector<std::uint8_t> want = fileBytes(kFixtures + name + ".ram.bin");
        CHECK(!want.empty());
        if (programArea(r) != want) {
            std::fprintf(stderr, "  %s: the program area differs from %s.ram.bin\n", name, name);
            CHECK(false);
        }
        CHECK_EQ(peek16(r, 0xFF01), 0x8030u);
        CHECK_EQ(peek16(r, 0xFF05), 0x8030u);   // MERGE: the start, as after typing
    }
}

// The PC-1403's BASIC area starts at E030; the lines are the same.
TEST(loader_pc1403_listing) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!boot(r, "PC-1403")) return;
    CHECK(r.done("open " + kFixtures + "program.bas"));
    CHECK(programArea(r) == fileBytes(kFixtures + "program.ram.bin"));
    CHECK_EQ(peek16(r, 0xFF01), 0xE030u);
}

// A tape image loads the lines its listing gives. PocketTools, which made
// these images, drops the space after REM that the ROM keeps (the
// fixtures' README): the listing is compared without it.
TEST(loader_tape_images_load_their_listings) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-loader");
    for (const char* name : {"TEST64", "TEST65", "CHRONO"}) {
        std::vector<std::uint8_t> bas = fileBytes(kFixtures + "tap/" + name + ".bas");
        std::string text(bas.begin(), bas.end());
        for (std::size_t at = text.find("REM "); at != std::string::npos; at = text.find("REM ", at)) text.erase(at + 3, 1);
        const std::string listing = tmp.str() + "/" + name + ".bas";
        writeFile(listing, std::vector<std::uint8_t>(text.begin(), text.end()));

        Run fromListing;
        if (!boot(fromListing, "PC-1403H")) return;
        CHECK(fromListing.done("open " + listing));
        Run fromTape;
        if (!boot(fromTape, "PC-1403H")) return;
        CHECK_EQ(fromTape.line("open " + kFixtures + "tap/" + name + ".tap"),
                 "done 1\nfile-kind " + std::string(name) + ".tap basic-program\n");
        const std::vector<std::uint8_t> a = programArea(fromTape);
        CHECK(a.size() > 2);
        if (a != programArea(fromListing)) {
            std::fprintf(stderr, "  %s.tap: the program area differs from its listing's\n", name);
            CHECK(false);
        }
        CHECK_EQ(fromTape.line("c1403 list-basic") == fromListing.line("c1403 list-basic"), true);
    }
}

// A loaded program LISTs and RUNs on the ROM.
TEST(loader_loaded_program_lists_and_runs) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!boot(r, "PC-1403H")) return;
    CHECK(r.done("open " + kFixtures + "tap/TEST64.tap"));
    modeKey(r);   // RUN
    CHECK(r.done("type RUN"));
    CHECK(r.done("wait"));
    CHECK_EQ(r.line("expect TEST OK"), std::string("done\n"));
    CHECK(r.done("key enter"));
    CHECK(r.done("wait"));
    modeKey(r);   // PRO
    CHECK(r.done("type LIST"));
    CHECK(r.done("wait"));
    CHECK_EQ(r.line("expect 10:REM AAAA"), std::string("done\n"));
}

// ID 71: the password as PASS "AB" stores it (FF09 F5, the characters, 00s;
// FF14 bit 5); a program without one clears it.
TEST(loader_password_of_a_tape_image) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!boot(r, "PC-1403H")) return;
    CHECK(r.done("open " + kFixtures + "tap/TEST64-PASS.tap"));
    CHECK(peek(r, 0xFF09, 8) == (std::vector<std::uint8_t>{0xF5, 'A', 'B', 0, 0, 0, 0, 0}));
    CHECK((peek(r, 0xFF14, 1).at(0) & 0x20) != 0);
    modeKey(r);   // RUN: the program runs, protected or not
    CHECK(r.done("type RUN"));
    CHECK(r.done("wait"));
    CHECK_EQ(r.line("expect TEST OK"), std::string("done\n"));
    CHECK(r.done("key enter"));
    CHECK(r.done("wait"));
    CHECK(r.done("open " + kFixtures + "tap/TEST64.tap"));
    CHECK(peek(r, 0xFF09, 8) == std::vector<std::uint8_t>(8, 0));
    CHECK((peek(r, 0xFF14, 1).at(0) & 0x20) == 0);
}

// CSAVE M (sde convert --start-address E030 of store5a.bin): LIDP &E100,
// LIA &5A, STD, RTN at E030; CALL &E030 stores 5A at E100.
TEST(loader_machine_code_goes_to_its_address_and_runs) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!boot(r, "PC-1403H")) return;
    CHECK_EQ(r.line("open " + kFixtures + "store5a.tap"), std::string("done 1\nfile-kind store5a.tap machine-code-program\n"));
    CHECK(peek(r, 0xE030, 7) == fileBytes(kFixtures + "store5a.bin"));
    CHECK_EQ(peek16(r, 0xFF03), 0x8031u);   // the BASIC area as it was
    modeKey(r);   // RUN
    CHECK(r.done("type CALL &E030"));
    CHECK(r.done("wait"));
    CHECK(peek(r, 0xE100, 1) == std::vector<std::uint8_t>{0x5A});
}

TEST(loader_refusals) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-loader");
    Run r;
    if (!boot(r, "PC-1403")) return;
    // E030 is RAM on the PC-1403 too; 8100 is not.
    CHECK(has(r.line("open " + kFixtures + "store5a.bin"),
              "refused: store5a.bin: Machine code without a header needs the address it goes to."));
    const std::string preset = tmp.str() + "/code.pc1403";
    const std::string bin = std::filesystem::absolute(kFixtures + "store5a.bin").generic_string();
    {
        std::ofstream p(preset);
        p << "format-version: 2\nmodel: PC-1403\nkeys:\n  - key: enter\nprogram:\n  file: " << bin << "\n  address: 0x8100\n";
    }
    CHECK(has(r.line("preset " + preset), "The code (&8100-&8106) does not fit into the RAM (&E000-&FFFF)."));
    // A damaged tape image: one body byte changed, its checksum no longer matches.
    std::vector<std::uint8_t> tap = fileBytes(kFixtures + "tap/TEST64.tap");
    tap[20] ^= 0x01;
    writeFile(tmp.str() + "/BAD.tap", tap);
    CHECK(has(r.line("open " + tmp.str() + "/BAD.tap"), "refused: BAD.tap: The tape image is damaged: "));
    // A file of a PC-1500 is not a PC-1403 program.
    writeFile(tmp.str() + "/text.bas", std::vector<std::uint8_t>{'h', 'e', 'l', 'l', 'o', '\n'});
    CHECK(has(r.line("open " + tmp.str() + "/text.bas"), "refused: text.bas: "));
    // Nothing was written by the refusals.
    CHECK_EQ(peek16(r, 0xFF03), 0xE031u);
}

// A bare program image (.img): the lines, here with their markers.
TEST(loader_bare_image) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-loader");
    writeFile(tmp.str() + "/quirks.img", fileBytes(kFixtures + "quirks.ram.bin"));
    Run r;
    if (!boot(r, "PC-1403H")) return;
    CHECK_EQ(r.line("open " + tmp.str() + "/quirks.img"), std::string("done 1\nfile-kind quirks.img basic-program\n"));
    CHECK(programArea(r) == fileBytes(kFixtures + "quirks.ram.bin"));
}

// A preset's program: after the boot's ENTER (ENTER at MEMORY ALL CLEAR
// would clear it again); then saved as a tape image and a listing, which
// load back to the same program area.
TEST(loader_preset_program_and_save) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-loader");
    const std::string preset = tmp.str() + "/prog.pc1403h";
    {
        std::ofstream p(preset);
        p << "format-version: 2\nmodel: PC-1403H\nkeys:\n  - key: enter\nprogram:\n  file: "
          << std::filesystem::absolute(kFixtures + "program.bas").generic_string() << "\n";
    }
    Run r;
    CHECK(r.server != nullptr);
    if (!r.server) return;
    CHECK_EQ(r.line("preset " + preset), std::string("done\n"));
    const std::vector<std::uint8_t> want = fileBytes(kFixtures + "program.ram.bin");
    CHECK(programArea(r) == want);
    CHECK(r.done("c1403 save-basic " + tmp.str() + "/SAVED.tap"));
    CHECK(r.done("c1403 save-basic " + tmp.str() + "/saved.bas"));
    for (const char* file : {"/SAVED.tap", "/saved.bas"}) {
        Run back;
        if (!boot(back, "PC-1403H")) return;
        CHECK(back.done("open " + tmp.str() + file));
        CHECK(programArea(back) == want);
    }
    // address: goes with code only.
    {
        std::ofstream p(preset);
        p << "format-version: 2\nmodel: PC-1403H\nprogram:\n  file: "
          << std::filesystem::absolute(kFixtures + "program.bas").generic_string() << "\n  address: 0xE030\n";
    }
    CHECK(has(r.line("check-preset " + preset), "address: goes with machine code; program.bas is BASIC."));
}

namespace {

// A preset of `model` that answers MEMORY ALL CLEAR, presses `modeKeys`
// BASIC keys (after the boot CAL; then RUN, PRO) and then has the program
// block `program`.
std::string typingPreset(const std::string& folder, const std::string& model, int modeKeys, const std::string& program) {
    const std::string path = folder + "/typed." + (model == "PC-1403H" ? "pc1403h" : "pc1403");
    std::ofstream p(path);
    p << "format-version: 2\nmodel: " << model << "\nkeys:\n  - key: enter\n";
    for (int i = 0; i < modeKeys; ++i) p << "  - key: basic\n";
    p << program;
    return path;
}

// The lines of a listing as a `text:` block.
std::string textBlock(const std::string& listing) {
    const std::vector<std::uint8_t> bytes = fileBytes(listing);
    std::string out = "program:\n  text: |\n";
    std::string line;
    for (char c : std::string(bytes.begin(), bytes.end())) {
        if (c == '\n') {
            out += "    " + line + "\n";
            line.clear();
        } else if (c != '\r') {
            line += c;
        }
    }
    if (!line.empty()) out += "    " + line + "\n";
    return out;
}

} // namespace

// A listing typed in by a preset (typed: true, text:) leaves the program
// area the ROM stored when the fixture's lines were typed, on both models.
TEST(loader_preset_types_listings_in) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-loader");
    const std::string bas = std::filesystem::absolute(kFixtures + "program.bas").generic_string();
    const std::vector<std::uint8_t> want = fileBytes(kFixtures + "program.ram.bin");
    for (const char* model : {"PC-1403H", "PC-1403"}) {
        for (const bool typed : {true, false}) {
            const std::string program =
                typed ? "program:\n  file: " + bas + "\n  typed: true\n" : textBlock(kFixtures + "program.bas");
            Run r;
            CHECK(r.server != nullptr);
            if (!r.server) return;
            CHECK_EQ(r.line("preset " + typingPreset(tmp.str(), model, 2, program)), std::string("done\n"));
            if (programArea(r) != want) {
                std::fprintf(stderr, "  %s, %s: the program area differs from program.ram.bin\n", model,
                             typed ? "typed: true" : "text:");
                CHECK(false);
            }
        }
    }
}

// Lines are typed in PRO mode only; length: is no field on the 1403.
TEST(loader_preset_typing_refusals) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-loader");
    Run r;
    CHECK(r.server != nullptr);
    if (!r.server) return;
    // One BASIC key after the boot: RUN (CAL, RUN, PRO in turn).
    const std::string run = typingPreset(tmp.str(), "PC-1403H", 1, "program:\n  text: |\n    10 END\n");
    CHECK(has(r.line("preset " + run),
              "The machine is not in PRO mode, where program lines are typed (the BASIC key switches to it)."));
    CHECK_EQ(peek16(r, 0xFF03), 0x8031u);   // nothing stored
    // A line the editor does not store is named; its ERROR is cleared and
    // the lines after it are stored (a line typed again as it was, too).
    const std::string bad =
        typingPreset(tmp.str(), "PC-1403H", 2, "program:\n  text: |\n    10 END\n    PRINT 1\n    20 END\n    20 END\n");
    CHECK(has(r.line("preset " + bad), ": 1 program line(s) not stored (too long, or rejected by the editor): \"PRINT 1\"."));
    CHECK_EQ(r.line("c1403 list-basic"), std::string("done 2\n10 END\n20 END\n"));
    // A line takes 79 characters; a longer one is not typed.
    const std::string fits = "10 REM " + std::string(72, 'A'), over = "20 REM " + std::string(73, 'B');
    const std::string longer =
        typingPreset(tmp.str(), "PC-1403H", 2, "program:\n  text: |\n    " + fits + "\n    " + over + "\n");
    CHECK(has(r.line("preset " + longer),
              ": 1 program line(s) not stored (too long, or rejected by the editor): \"" + over + "\"."));
    CHECK_EQ(r.line("c1403 list-basic"), "done 1\n" + fits + "\n");
    const std::string bin = std::filesystem::absolute(kFixtures + "store5a.bin").generic_string();
    const std::string length =
        typingPreset(tmp.str(), "PC-1403H", 0, "program:\n  file: " + bin + "\n  address: 0xE030\n  length: 7\n");
    CHECK(has(r.line("check-preset " + length),
              "program: has no field length; its fields are file, text, typed and address."));
}

namespace {

// 64 KB with the RAM from `ramStart` and the BASIC pointers set.
class FakeMemory final : public c1403::ProgramMemory {
public:
    FakeMemory(std::uint16_t ramStart, std::uint16_t basic, std::uint16_t variables) : ramStart_(ramStart) {
        set16(c1403::program::kBasicStart, basic);
        set16(c1403::program::kVariables, variables);
    }
    std::uint16_t ramStart() const override { return ramStart_; }
    std::uint8_t peek(std::uint16_t a) const override { return bytes_[a]; }
    Write write(std::uint16_t a, const std::uint8_t* data, std::size_t size) override {
        for (std::size_t i = 0; i < size; ++i) bytes_[(a + i) & 0xFFFF] = data[i];
        return {true, 0};
    }

private:
    void set16(std::uint16_t a, std::uint16_t v) {
        bytes_[a] = static_cast<std::uint8_t>(v);
        bytes_[a + 1] = static_cast<std::uint8_t>(v >> 8);
    }
    std::uint16_t ramStart_;
    std::vector<std::uint8_t> bytes_ = std::vector<std::uint8_t>(0x10000, 0);
};

} // namespace

// What the loaded code's reply advises, by where the code lies.
TEST(loader_code_advice) {
    using c1403::program::codeAdvice;
    const FakeMemory h(0x8000, 0x8030, 0xF000);   // PC-1403H, BASIC at its default start
    const auto inBasic = codeAdvice(h, 0x8030, 0x8036);
    CHECK_EQ(inBasic.newCommand, std::string("POKE &FF01,&37,&80"));
    CHECK_EQ(inBasic.newNote, std::string("Type it in RUN mode, then NEW in PRO mode (it erases the BASIC program): "
                                          "BASIC then starts right after the code, at &8037."));
    CHECK_EQ(inBasic.callCommand, std::string("CALL &8030"));
    const auto system = codeAdvice(h, 0x8010, 0x8016);
    CHECK_EQ(system.newCommand, std::string());
    CHECK_EQ(system.newNote, std::string("The code lies in &8000-&802F, where the ROM keeps copies of its system "
                                         "variables; load it at &8030 or higher."));
    const FakeMemory moved(0xE000, 0xE830, 0xF000);   // PC-1403, BASIC moved up by 2 KB
    const auto below = codeAdvice(moved, 0xE030, 0xE036);
    CHECK_EQ(below.newCommand, std::string());
    CHECK_EQ(below.newNote, std::string("BASIC starts at &E830, after the code, so it does not reach it."));
    const auto top = codeAdvice(moved, 0xEFF0, 0xEFFF);
    CHECK_EQ(top.newCommand, std::string());
    CHECK_EQ(top.newNote, std::string("The code reaches the variables (from &F000), so no BASIC start keeps BASIC off it."));
    const FakeMemory unset(0x8000, 0x0000, 0x0000);   // MEMORY ALL CLEAR not answered
    const auto none = codeAdvice(unset, 0x8030, 0x8036);
    CHECK_EQ(none.newCommand, std::string());
    CHECK_EQ(none.newNote, std::string("The BASIC pointers frame no BASIC area yet (MEMORY ALL CLEAR not answered?), so "
                                       "there is no advice on keeping BASIC off the code."));
    CHECK_EQ(none.callCommand, std::string("CALL &8030"));
}

// The advice followed on the ROM: POKE in RUN mode, NEW in PRO mode move
// BASIC behind code loaded at its start, and a line typed then leaves the
// code as it was.
TEST(loader_code_advice_on_the_rom) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-loader");
    const std::string bin = std::filesystem::absolute(kFixtures + "store5a.bin").generic_string();
    Run r;
    CHECK(r.server != nullptr);
    if (!r.server) return;
    // One BASIC key after the boot: RUN.
    CHECK_EQ(r.line("preset " + typingPreset(tmp.str(), "PC-1403H", 1,
                                             "program:\n  file: " + bin + "\n  address: 0x8030\n")),
             std::string("done\n"));
    const std::vector<std::uint8_t> code = fileBytes(kFixtures + "store5a.bin");
    CHECK(peek(r, 0x8030, 7) == code);
    CHECK(r.done("type POKE &FF01,&37,&80"));
    CHECK(r.done("wait"));
    modeKey(r);   // PRO
    CHECK(r.done("type NEW"));
    CHECK(r.done("wait"));
    CHECK_EQ(peek16(r, 0xFF01), 0x8037u);
    CHECK(r.done("type 10 END"));
    CHECK(r.done("wait"));
    CHECK_EQ(r.line("c1403 list-basic"), std::string("done 1\n10 END\n"));
    CHECK(peek(r, 0x8030, 7) == code);
}
