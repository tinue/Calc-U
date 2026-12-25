// The RAM cards of the PC-1360 and the PC-1475: the board's address table for every pair of
// sizes, a card coming and going, the card as switching off leaves it, the
// card file (app/MediaKinds1403), and on the real ROM through the harness a
// card made, Name & Saved while the program runs, swapped for a fresh one,
// and loaded by a fresh machine with its program; a change to the named card
// saved by itself; the PC-1475's RAM disk on a card of 64 KB; the cards a source's .mem1 and .mem2 name
// (app/PresetRules1403). Skipped without the PC-1360's ROMs where they are needed.

#include <cstdint>
#include <filesystem>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "../app/MediaKinds1403.hpp"
#include "../app/PresetRules1403.hpp"
#include "HarnessRun1403.hpp"
#include "Machine/RamCard.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "testing/Files.hpp"
#include "testing/TempFolder.hpp"

namespace {

namespace fs = std::filesystem;
using c1403::Board;
using calcu::testing::readText;
using c1403::test::command;
using c1403::test::has;
using c1403::test::mode;
using c1403::test::Run;
using calcu::testing::TempFolder;

constexpr std::uint8_t kOpen = Board::kOpenBus;

// A card of `size` bytes, each byte `fill`.
std::vector<std::uint8_t> card(std::size_t size, std::uint8_t fill) { return std::vector<std::uint8_t>(size, fill); }

// Each card's bytes the slot's number (1, 2), the CPU reading them back.
bool reads(const Board& b, std::uint32_t from, std::uint32_t to, std::uint8_t want) {
    for (std::uint32_t a = from; a < to; a += 0x100)
        if (b.peek(static_cast<std::uint16_t>(a)) != want) {
            std::fprintf(stderr, "  %04X: %02X, not %02X\n", a, b.peek(static_cast<std::uint16_t>(a)), want);
            return false;
        }
    return true;
}

} // namespace

// The service manual's table (PC-1403-Ref PC-1360-Memory-Map.md, RAM
// cards), SLOT as the ROM writes it: two cards of 32 KB or less together
// back to back at the top, slot 2's above, 08-0B naming its size; more than
// 32 KB together, 04: each card from 8000 in its own bank, repeating. The
// PC-1475's is the same (PC-1475-Memory-Map.md).
void checkCardTable(const char* model) {
    const char* const pinOut = c1403::modelOf(model)->cardPinOut();
    for (std::size_t s1 : c1403::kRamCardSizes)
        for (std::size_t s2 : c1403::kRamCardSizes) {
            if (!c1403::ramCardFits(s1, pinOut) || !c1403::ramCardFits(s2, pinOut)) continue;
            Board b = c1403::test::boardOf(model);
            CHECK(b.cardSlots()->setCard(0, card(s1, 1)));
            CHECK(b.cardSlots()->setCard(1, card(s2, 2)));
            if (s1 + s2 <= 0x8000) {
                std::uint8_t code = 0x08;
                for (std::size_t w = 0x800; w < s2; w <<= 1) ++code;
                b.write(0x3C00, code);
                const std::uint32_t top = 0x10000 - static_cast<std::uint32_t>(s2);
                const std::uint32_t low = top - static_cast<std::uint32_t>(s1);
                CHECK(reads(b, top, 0x10000, 2));
                CHECK(reads(b, low, top, 1));
                CHECK(reads(b, 0x8000, low, kOpen));
            } else {
                b.write(0x3C00, c1403::RamCards::kSlotBanked);
                b.outF(0x00);
                CHECK(reads(b, 0x8000, 0x10000, 1));
                b.outF(0x04);
                CHECK(reads(b, 0x8000, 0x10000, 2));
            }
        }
}

TEST(board1360_card_table) { checkCardTable(c1403::kPc1360); }
TEST(board1475_card_table) { checkCardTable(c1403::kPc1475); }

// The PC-1475's card page (3600) drives A15 and A16 of the cards: a card of 64
// KB has its halves on pages 0 and 1 and again on 2 and 3; a smaller one
// repeats on every page, which the ROM's size probe looks for. The PC-1360's
// register at 3600 leaves its cards alone.
TEST(board1475_card_page) {
    for (std::size_t size : c1403::kRamCardSizes) {
        Board b = c1403::test::boardOf(c1403::kPc1475);
        std::vector<std::uint8_t> bytes(size);
        for (std::size_t i = 0; i < size; ++i) bytes[i] = static_cast<std::uint8_t>((i >> 8) ^ i);
        CHECK(b.cardSlots()->setCard(1, bytes));
        b.outF(0x04);
        for (std::uint32_t page = 0; page < 4; ++page) {
            b.write(0x3600, static_cast<std::uint8_t>(page | 0xF8));   // two bits of the register count
            bool same = true;
            for (std::uint32_t a = 0x8000; a < 0x10000; a += 0x101)
                same = same && b.read(static_cast<std::uint16_t>(a)) == bytes[(page * 0x8000 + a - 0x8000) % size];
            CHECK(same);
        }
        CHECK_EQ(b.cardSlots()->cardsStart(), 0x10000u - static_cast<std::uint32_t>(std::min<std::size_t>(size, 0x8000)));
    }
    Board b = c1403::test::boardOf(c1403::kPc1475);
    CHECK(b.cardSlots()->setCard(1, card(0x10000, 0)));
    b.outF(0x04);
    b.write(0x3600, 0x01);
    b.write(0x8000, 0x5A);
    CHECK_EQ(b.cardSlots()->card(1)[0x8000], 0x5A);
    b.write(0x3600, 0x00);
    CHECK_EQ(b.read(0x8000), 0x00);
    CHECK_EQ(b.read(0x3600), kOpen);   // write-only

    Board other = c1403::test::boardOf(c1403::kPc1360);
    CHECK(other.cardSlots()->setCard(0, card(0x8000, 7)));
    other.write(0x3600, 0x01);
    CHECK(reads(other, 0x8000, 0x10000, 7));
}

// A card goes in and out at any time; only its sizes are taken. A write
// that changes a byte moves its slot's revision, as does each change of
// card; a cold start keeps the card.
TEST(board1360_card_in_and_out) {
    Board b = c1403::test::boardOf(c1403::kPc1360);
    CHECK(!b.cardSlots()->setCard(0, card(0xC00, 0)));
    CHECK(!b.cardSlots()->setCard(0, card(0x10000, 0)));
    CHECK(b.cardSlots()->card(0).empty());
    CHECK_EQ(b.peek(0x8000), kOpen);
    CHECK(b.cardSlots()->setCard(0, card(0x2000, 0)));
    const std::uint64_t r = b.cardSlots()->cardRevision(0);
    b.write(0xE000, 0x00);   // the same byte
    CHECK_EQ(b.cardSlots()->cardRevision(0), r);
    b.write(0xE000, 0x5A);
    CHECK_EQ(b.cardSlots()->cardRevision(0), r + 1);
    CHECK_EQ(b.cardSlots()->cardRevision(1), std::uint64_t{0});
    b.coldStart();
    CHECK_EQ(b.peek(0xE000), 0x5A);
    const std::vector<std::uint8_t> out = b.cardSlots()->takeCard(0);
    CHECK_EQ(out.size(), std::size_t{0x2000});
    CHECK_EQ(out[0], 0x5A);
    CHECK(b.cardSlots()->card(0).empty());
    CHECK_EQ(b.peek(0xE000), kOpen);
    CHECK(b.cardSlots()->cardRevision(0) > r + 1);
}

// While the CPU runs, the card leaves as switching off would leave it: FFF4
// A5 and the system cells FFD6-FFF4 and FFF6-FFFF in the header at the
// memory's base + 06 and + 26; the card in the slot is not changed.
TEST(board1360_card_switched_off) {
    Board b = c1403::test::boardOf(c1403::kPc1360);
    CHECK(b.cardSlots()->setCard(0, card(0x8000, 0)));
    for (std::uint16_t a = 0xFFD6; a != 0; ++a) b.write(a, static_cast<std::uint8_t>(a & 0xFF));
    b.write(0xFFF7, 0x80);   // the memory from 8000: real addresses
    const std::vector<std::uint8_t> off = b.cardSlots()->cardSwitchedOff(0);
    CHECK_EQ(off[0x7FF4], 0xA5);
    CHECK_EQ(off[0x06], 0xD6);
    CHECK_EQ(off[0x23], 0xF3);
    CHECK_EQ(off[0x24], 0xA5);   // FFF4, the mark
    CHECK_EQ(off[0x25], 0x00);   // FFF5 left out
    CHECK_EQ(off[0x26], 0xF6);
    CHECK_EQ(off[0x27], 0x80);   // FFF7
    CHECK_EQ(off[0x2F], 0xFF);
    CHECK_EQ(b.peek(0xFFF4), 0xF4);   // the slot's card as it was
    CHECK_EQ(b.cardSlots()->card(0)[0x06], 0x00);
}

// The PC-1475's RAM file card in slot 2 holds no BASIC memory: it leaves as it
// is, and the memory's mark goes to the card in slot 1, whichever card and
// page the ROM has selected.
TEST(board1475_file_card_switched_off) {
    for (const bool c1 : {false, true})
        for (const std::uint8_t page : {0, 1}) {
            Board b = c1403::test::boardOf(c1403::kPc1475);
            std::vector<std::uint8_t> memory = card(0x8000, 0), files = card(0x10000, 0x80);
            memory[0x7FF7] = 0x80;   // the memory from 8000: real addresses
            for (std::uint8_t i = 0; i < 6; ++i) files[i] = static_cast<std::uint8_t>(0xA0 + i);
            CHECK(b.cardSlots()->setCard(0, memory));
            CHECK(b.cardSlots()->setCard(1, files));
            b.outF(c1 ? 0x04 : 0x00);
            b.write(0x3600, page);
            CHECK(b.cardSlots()->cardSwitchedOff(1) == files);
            const std::vector<std::uint8_t> off = b.cardSlots()->cardSwitchedOff(0);
            CHECK_EQ(off[0x7FF4], 0xA5);
            CHECK_EQ(off[0x24], 0xA5);
            CHECK_EQ(off[0x27], 0x80);
        }
}

// The file of a card: written and read back, every size; the sizes and the
// encoding checked; Name & Save keeps the file's description.
TEST(ram_card_file) {
    c1403::RamCardFile f;
    f.header.name = "Programs";
    f.bytes = card(0x2000, 0);
    f.bytes[0x31] = 0x42;
    f.bytes[0x1800] = 0x01;   // a line above 4 KB
    const std::string written = c1403::formatRamCardFile("Calc-U-1600", f, "2026-12-16T10:00:00Z");
    CHECK(has(written, "# Calc-U-1600 RAM card\nformat: ram-card\nformat-version: 1\ncard-name: \"Programs\"\n"));
    CHECK(has(written, "size-kb: 8\ncontent:\n  encoding: addressed-hex\n  bytes: |\n"));
    c1403::RamCardFile back;
    std::string error;
    CHECK(c1403::parseRamCardFile(written, &back, &error));
    CHECK_EQ(back.header.name, std::string("Programs"));
    CHECK(back.bytes == f.bytes);
    for (std::size_t size : c1403::kRamCardSizes) {
        f.bytes = card(size, 0x11);
        CHECK(c1403::parseRamCardFile(c1403::formatRamCardFile("Calc-U-1600", f, ""), &back, &error));
        CHECK_EQ(back.bytes.size(), size);
    }
    std::string bad = written;
    bad.replace(bad.find("size-kb: 8"), 10, "size-kb: 6");
    CHECK(!c1403::parseRamCardFile(bad, &back, &error));
    CHECK(has(error, "not 2, 4, 8, 16, 32 or 64"));
    bad = written;
    bad.replace(bad.find("size-kb: 8"), 10, "size-kb: 4");   // the bytes of 8 KB
    CHECK(!c1403::parseRamCardFile(bad, &back, &error));
    // Without `content` the card is empty.
    CHECK(c1403::parseRamCardFile(written.substr(0, written.find("content:")), &back, &error));
    CHECK(back.bytes == card(0x2000, 0));

    const c1403::RamCardCodec codec("Calc-U-1600");
    f.header.description = "Kept";
    f.bytes = card(0x800, 0);
    const calcu::media::ReadOutcome r = codec.read(c1403::formatRamCardFile("Calc-U-1600", f, ""), {});
    CHECK(r.status == calcu::media::ReadOutcome::Status::Read);
    CHECK_EQ(r.info.name, std::string("Programs"));
    calcu::media::MediumCodec::Write w;
    w.name = "Copy";
    w.content = r.info.content;
    w.source = c1403::formatRamCardFile("Calc-U-1600", f, "");
    std::string problem;
    const auto files = codec.write(w, problem);
    CHECK_EQ(files.size(), std::size_t{1});
    CHECK(!files.empty() && has(files.front().bytes, "card-name: \"Copy\"\ndescription: \"Kept\"\n"));
    w.content = nullptr;
    CHECK(codec.write(w, problem).empty());
    CHECK_EQ(problem, std::string("It is not a RAM card."));
}

// The bundled cards: a template of every size, empty, each with a place of
// its own in the picker, and the catalogue's peripheral made from it. Presets
// name a card by its name (`slot-1: { name: RAM card 32 KB }`).
TEST(ram_card_bundled_files) {
    std::set<std::string> sorts;
    std::set<std::size_t> sizes;
    for (const auto& f : fs::directory_iterator(c1403::test::kCardsDir)) {
        if (!f.path().filename().string().ends_with(".ramcard.yaml")) continue;   // the module definitions beside them
        c1403::RamCardFile file;
        std::string error;
        CHECK(c1403::parseRamCardFile(readText(f.path()), &file, &error));
        CHECK_EQ(error, std::string());
        CHECK(file.header.isTemplate && !file.header.description.empty());
        CHECK(!file.header.menuSort.empty() && sorts.insert(file.header.menuSort).second);
        CHECK(sizes.insert(file.bytes.size()).second);
        CHECK(file.bytes == card(file.bytes.size(), 0));
        CHECK_EQ(file.header.name, "RAM card " + std::to_string(file.bytes.size() / 1024) + " KB");
        const auto* d = c1403::test::cardCatalogue().peripheral(
            calcu::machine::PeripheralId{c1403::ramCardPeripheral(file.bytes.size())});
        CHECK(d != nullptr);
        if (d) CHECK_EQ(d->name, file.header.name);
    }
    CHECK_EQ(sizes.size(), std::size(c1403::kRamCardSizes));
}

// The PC-1360 as the model alone has both slots empty and shows only an
// asterisk, as the real machine does: no prompt, no RUN mode.
TEST(ram_card_pc1360_without_a_card) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    Run r;
    CHECK(r.server != nullptr);
    if (!r.server) return;
    CHECK_EQ(r.line("model PC-1360"), std::string("done\n"));
    const std::string caps = r.line("capabilities");
    CHECK(has(caps, "place slot-1 empty\n"));
    CHECK(has(caps, "place slot-2 empty\n"));
    CHECK(r.done("wait 5s"));
    const std::string shown = r.line("display-text");
    CHECK(has(shown, "*"));
    CHECK(!has(shown, "CLEAR") && !has(shown, "RUN"));
}

// Its bundled startup preset: a 32 KB card, cleared, in RUN mode with BASIC
// from 8030.
TEST(ram_card_pc1360_startup_preset) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    Run r;
    CHECK(r.done("model PC-1360"));
    CHECK(r.done("preset examples/pc1360/startup/default-pc1360.pc1360"));
    CHECK(r.done("wait"));
    CHECK(has(r.line("capabilities"), "place slot-1 RAM-32K\n"));
    CHECK(has(r.line("display-text"), "RUN MODE"));
}

// With a fresh 32 KB card in slot 1 the PC-1360 asks before it clears it;
// slot 2 is empty. Each slot lists the five bundled cards that fit once, smallest
// first, with their descriptions.
TEST(ram_card_pc1360_slots) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    Run r;
    if (!c1403::test::started(r, c1403::kPc1360)) return;
    const std::string caps = r.line("capabilities");
    CHECK(has(caps, "capability module-medium slot-1/module-medium peripheral:RAM-32K@slot-1\n"));
    CHECK(has(caps, "place slot-1 RAM-32K\n"));
    CHECK(has(caps, "place slot-2 empty\n"));
    CHECK(r.done("wait"));
    CHECK(has(r.line("display-text"), "RAM CARD S1 CLEAR O.K. ?"));
    const std::string media = r.line("media");
    const std::size_t picker = media.find("\"picker\"");
    std::size_t last = picker;
    CHECK(!has(media, "\"id\":\"module:RAM-"));
    CHECK(has(media, "8 KB battery-backed RAM"));
    for (const char* file : {"ram02k", "ram04k", "ram08k", "ram16k", "ram32k"}) {
        const std::size_t at = media.find(std::string("\"id\":\"bundled:") + file + ".ramcard.yaml\"", picker);
        CHECK(at != std::string::npos && at > last);
        last = at;
    }
    CHECK(!has(media.substr(picker), "ram64k"));
    CHECK_EQ(r.line("attach slot-2 RAM-64K"), std::string("refused: The RAM card 64 KB does not fit slot-2.\n"));
    CHECK_EQ(r.line("attach slot-2 RAM-8K"), std::string("done\n"));
    CHECK(has(r.line("capabilities"), "place slot-2 RAM-8K\n"));
}

// The PC-1350 runs without a card and takes the 8 and the 16 KB one, which
// its picker lists; the others are refused, by a command and by a preset.
TEST(ram_card_pc1350_slot) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1350), c1403::test::noRoms(c1403::kPc1350));
    Run r;
    CHECK(r.done("model PC-1350"));
    CHECK(r.done("wait"));
    CHECK(has(r.line("capabilities"), "place slot-1 empty\n"));
    CHECK(!has(r.line("capabilities"), "place slot-2"));
    CHECK(has(r.line("display-text"), "RUN MODE"));
    const std::string media = r.line("media");
    const std::size_t picker = media.find("\"picker\"");
    for (const char* file : {"ram02k", "ram04k", "ram08k", "ram16k", "ram32k"}) {
        const bool fits = std::string(file) == "ram08k" || std::string(file) == "ram16k";
        CHECK_EQ(media.find(std::string("\"id\":\"bundled:") + file + ".ramcard.yaml\"", picker) != std::string::npos, fits);
    }
    for (const char* card : {"2", "4", "32"})
        CHECK_EQ(r.line("attach slot-1 RAM-" + std::string(card) + "K"),
                 "refused: The RAM card " + std::string(card) + " KB does not fit slot-1.\n");
    CHECK(r.done("attach slot-1 RAM-16K"));
    CHECK(has(r.line("capabilities"), "place slot-1 RAM-16K\n"));
    TempFolder tmp("c1350-ram-card");
    const std::string preset = tmp.str() + "/big.pc1350";
    std::ofstream(preset, std::ios::binary) << "format-version: 2\nmodel: PC-1350\nslot-1: { name: RAM card 32 KB }\n";
    CHECK(r.line("preset " + preset).starts_with("refused"));
}

// A card Name & Saved while its program runs, swapped for a fresh one
// (which the ROM asks to clear), then loaded by a fresh machine: the
// program is there, and a change made after Name & Save is in it too.
TEST(ram_card_saved_and_loaded) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    TempFolder save("c1360-ram-card");
    calcu::harness::RunOptions o;
    o.saveFolder = save.str();
    {
        Run r(o);
        if (!c1403::test::started(r, c1403::kPc1360)) return;
        CHECK(r.done("wait"));
        CHECK(r.done("key y"));
        CHECK(r.done("wait"));
        CHECK(mode(r, "PRO"));
        c1403::test::typeLines(r, {"10 PRINT 6*7"});
        CHECK(r.done("saveas { place: slot-1, as: live, name: Prog }"));
        CHECK(fs::exists(save.path() / "RAM cards" / "Prog.ramcard.yaml"));
        c1403::test::typeLines(r, {"10 PRINT 6*8"});   // autosaved
        CHECK(mode(r, "RUN"));
        CHECK(has(command(r, "RUN"), "48."));
        CHECK_EQ(r.line("attach slot-1 RAM-8K"), std::string("done\n"));
        CHECK(r.done("wait"));
        CHECK(has(r.line("display-text"), "RAM CARD S1 CLEAR O.K. ?"));
    }
    const std::string file = readText(save.path() / "RAM cards" / "Prog.ramcard.yaml");
    CHECK(has(file, "card-name: \"Prog\"\nsaved: "));
    CHECK(has(file, "size-kb: 32\n"));
    const fs::path preset = save.path() / "load.pc1360";
    std::ofstream(preset) << "format-version: 2\nmodel: PC-1360\nslot-1: { name: Prog }\n";
    Run r(o);
    CHECK(r.done("preset " + preset.generic_string()));
    CHECK(r.done("wait"));
    CHECK(!has(r.line("display-text"), "CLEAR"));
    CHECK(mode(r, "RUN"));
    CHECK(has(command(r, "RUN"), "48."));
}

// The PC-1475 with 32 KB in slot 1 and 64 KB in slot 2: as memory the big card
// counts for 32 KB; with SET MEM "1" and INIT "F:" it is the RAM disk of
// 58624 bytes (229 clusters of 256), a card of 32 KB one of 28160. Files fill
// both of its halves and come back, also on a fresh machine from the saved card.
TEST(ram_card_pc1475_ram_disk) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1475), c1403::test::noRoms(c1403::kPc1475));
    TempFolder save("c1475-ram-disk");
    calcu::harness::RunOptions o;
    o.saveFolder = save.str();
    const auto listing = [](int n) {
        std::string text;
        for (int i = 1; i <= 180; ++i)
            text += std::to_string(10 * i) + " PRINT \"FILE " + std::to_string(n) + " LINE " + std::to_string(i) +
                    " ABCDEFGHIJKLMNOPQRSTUVWXYZ\"\n";
        return text;
    };
    const auto file = [&](int n) { return save.path() / ("f" + std::to_string(n) + ".bas"); };
    constexpr int kFiles = 6;   // of about 8 KB
    const auto loads = [&](Run& r) {
        for (int n = 1; n <= kFiles; ++n) {
            command(r, "LOAD \"F:P" + std::to_string(n) + "\"");
            CHECK(r.line("list-basic") == "done 180\n" + listing(n));   // CHECK_EQ would print 180 lines
        }
    };
    // Cold-booted with 32 KB in slot 1 and `card` in slot 2, INIT "F:" done.
    const auto disk = [](Run& r, const std::string& card, const std::string& bytes) {
        CHECK(r.done("model PC-1475"));
        CHECK(r.done("attach slot-1 RAM-32K"));
        CHECK(r.done("attach slot-2 " + card));
        CHECK(r.done("cold-boot"));
        CHECK(r.done("wait"));
        CHECK(has(r.line("display-text"), "RAM CARD S1 CLEAR O.K. ?"));
        CHECK(r.done("key y"));
        CHECK(r.done("wait"));
        CHECK(has(command(r, "SET MEM \"1\""), ">"));
        CHECK(has(command(r, "INIT \"F:\""), ">"));
        CHECK(has(command(r, "DSKF 3"), " " + bytes + "."));
    };
    {
        Run r(o);
        disk(r, "RAM-32K", "28160");
    }
    {
        Run r(o);
        disk(r, "RAM-64K", "58624");
        for (int n = 1; n <= kFiles; ++n) {
            calcu::testing::writeText(file(n), listing(n));
            CHECK(r.done("open " + file(n).generic_string()));
            r.line("wait");
            CHECK(!has(command(r, "SAVE \"F:P" + std::to_string(n) + "\""), "ERROR"));
        }
        CHECK(!has(command(r, "DSKF 3"), "58624"));
        CHECK(r.done("saveas { place: slot-1, as: live, name: Memory }"));
        CHECK(r.done("saveas { place: slot-2, as: live, name: Disk }"));
    }
    CHECK(has(readText(save.path() / "RAM cards" / "Disk.ramcard.yaml"), "size-kb: 64\n"));
    // Both cards back: the memory with its last program, nothing asked.
    const fs::path preset = save.path() / "load.pc1475";
    calcu::testing::writeText(preset, "format-version: 2\nmodel: PC-1475\nslot-1: { name: Memory }\nslot-2: { name: Disk }\n");
    Run r(o);
    CHECK(r.done("preset " + preset.generic_string()));
    CHECK(r.done("wait"));
    CHECK(!has(r.line("display-text"), "CLEAR"));
    CHECK(r.line("list-basic") == "done 180\n" + listing(kFiles));
    loads(r);
}

// A card of 64 KB in slot 1 is a memory of 32 KB.
TEST(ram_card_pc1475_64k_as_memory) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1475), c1403::test::noRoms(c1403::kPc1475));
    std::string free[2];
    for (const int i : {0, 1}) {
        Run r;
        CHECK(r.done("model PC-1475"));
        CHECK(r.done(i ? "attach slot-1 RAM-64K" : "attach slot-1 RAM-32K"));
        CHECK(r.done("cold-boot"));
        CHECK(r.done("wait"));
        CHECK(r.done("key y"));
        CHECK(r.done("wait"));
        free[i] = command(r, "MEM");
    }
    CHECK(has(free[0], " 31134."));
    CHECK_EQ(free[1], free[0]);
}

// ── The cards a source names (.mem1, .mem2) ─────────────────────────────

namespace {

using calcu::presets::SourceModules;

// What the rules of `model` answer: "slot-1 RAM-8K, slot-2 RAM-2K", or the refusal.
std::string sourcePlaces(const char* model, const SourceModules& m) {
    const c1403::DisplayFont1403 font{};
    c1403::PresetRules1403 rules(font);
    const calcu::machine::ModelId id{model};
    const auto places = calcu::presets::placesOfSource(m, rules.productName(), id, rules.forModel(id).sourceSlots(),
                                                       c1403::test::cardCatalogue());
    if (const auto* why = std::get_if<std::string>(&places)) return *why;
    std::string out;
    for (const auto& r : std::get<0>(places))
        out += (out.empty() ? "" : ", ") + r.place.steps.front().value + " " + r.peripheral.value;
    return out;
}

} // namespace

TEST(source_cards_every_size_in_each_slot) {
    const std::pair<const char*, const char*> cards[] = {
        {"card2k", "RAM-2K"}, {"card4k", "RAM-4K"}, {"card8k", "RAM-8K"}, {"card16k", "RAM-16K"}, {"card32k", "RAM-32K"}};
    for (const auto& [name, id] : cards) {
        CHECK_EQ(sourcePlaces(c1403::kPc1360, {"", name, ""}), std::string("slot-1 ") + id);
        CHECK_EQ(sourcePlaces(c1403::kPc1360, {"", "", name}), std::string("slot-2 ") + id);
    }
    CHECK_EQ(sourcePlaces(c1403::kPc1360, {"", "card8k", "card2k"}), std::string("slot-1 RAM-8K, slot-2 RAM-2K"));
    CHECK_EQ(sourcePlaces(c1403::kPc1475, {"", "card32k", "card64k"}), std::string("slot-1 RAM-32K, slot-2 RAM-64K"));
    CHECK_EQ(sourcePlaces(c1403::kPc1360, {}), std::string());
    CHECK_EQ(sourcePlaces(c1403::kPc1460, {"", "card8k", ""}), std::string("slot-1 RAM-8K"));   // its one slot
    CHECK_EQ(sourcePlaces(c1403::kPc1350, {"", "card16k", ""}), std::string("slot-1 RAM-16K"));
}

TEST(source_cards_refused) {
    CHECK_EQ(sourcePlaces(c1403::kPc1360, {"card8k", "", ""}),
             std::string("The PC-1360 takes .mem1 and .mem2, not the source's .mem."));
    CHECK_EQ(sourcePlaces(c1403::kPc1360, {"", "card3k", ""}),
             std::string("The source's .mem1 names card3k, a module Calc-U-1600 does not have."));
    CHECK_EQ(sourcePlaces(c1403::kPc1360, {"", "card8k", "ce161"}),
             std::string("The source's .mem2 names ce161, a module Calc-U-1600 does not have."));
    for (const c1403::Model1403& m : c1403::models()) {
        if (m.cardSlots()) continue;
        const char* const model = m.id;
        const std::string takes = "The " + std::string(model) + " takes no memory module (the source's ";
        CHECK_EQ(sourcePlaces(model, {"ce161", "", ""}), takes + ".mem).");
        CHECK_EQ(sourcePlaces(model, {"", "card8k", ""}), takes + ".mem1).");
        CHECK_EQ(sourcePlaces(model, {"", "card8k", "card8k"}), takes + ".mem1 and .mem2).");
        CHECK_EQ(sourcePlaces(model, {}), std::string());
    }
}
