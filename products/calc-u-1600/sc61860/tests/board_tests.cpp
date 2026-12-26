// The boards without ROMs: address decoding, the bank latch, the LCD mapping
// and the key matrix of the PC-1403/1403H/1460, of the PC-1401/1402,
// of the PC-1360 and of the PC-1261.

#include <cstdint>
#include <string>
#include <vector>

#include "Test1403.hpp"
#include "TestHarness.hpp"

using c1403::Board;
using c1403::Sc61860Lcd;

TEST(board1403_ram_and_open_bus) {
    Board b = c1403::test::boardOf(c1403::kPc1403H);
    b.write(0x8000, 0x11);
    b.write(0xFFFF, 0x22);
    CHECK_EQ(b.read(0x8000), 0x11);
    CHECK_EQ(b.read(0xFFFF), 0x22);
    CHECK_EQ(b.read(0x2000), Board::kOpenBus);
    // The PC-1403's 8 KB: E000-FFFF with images at 8000, A000, C000 (A13-A15
    // not at the RAM): Exxx is 8xxx, Axxx, Cxxx and Fxxx is 9xxx, Bxxx, Dxxx.
    Board small = c1403::test::boardOf(c1403::kPc1403);
    small.write(0xE123, 0x5A);
    CHECK_EQ(small.read(0x8123), 0x5A);
    CHECK_EQ(small.read(0xA123), 0x5A);
    CHECK_EQ(small.read(0xC123), 0x5A);
    small.write(0xBFFF, 0xA5);   // written through an image
    CHECK_EQ(small.read(0xFFFF), 0xA5);
    CHECK_EQ(small.read(0x9FFF), 0xA5);
    CHECK_EQ(small.read(0xDFFF), 0xA5);
    CHECK_EQ(small.read(0xE123), 0x5A);
    // The 32 KB of the PC-1403H have no images.
    b.write(0xE123, 0x33);
    CHECK_EQ(b.read(0x8123), 0x00);
    CHECK_EQ(b.read(0xE123), 0x33);
}

TEST(board1403_bank_latch) {
    Board b = c1403::test::boardOf(c1403::kPc1403H);
    std::vector<std::uint8_t> banks[4];
    for (int i = 0; i < 4; ++i) banks[i].assign(Board::kBankSize, static_cast<std::uint8_t>(0xA0 + i));
    c1403::test::loadRoms(b, {{}, banks[0], banks[1], banks[2], banks[3]});
    b.write(0x3C00, 0x0A);
    CHECK_EQ(b.read(0x4000), 0xA2);
    CHECK_EQ(b.read(0x3C00), 0x0A);
    CHECK_EQ(b.read(0x3DFF), 0x0A);   // the whole 512-byte block
    b.write(0x3C00, 0x0B);
    CHECK_EQ(b.read(0x7FFF), 0xA3);
}

TEST(board1403_display_ram_and_image) {
    Board b = c1403::test::boardOf(c1403::kPc1403H);
    b.write(0x3000, 0x7C);
    CHECK_EQ(b.read(0x3100), 0x7C);   // image at 3100
    CHECK_EQ(Sc61860Lcd::pc1403().columnOffset(1, 0), 0x00);
    CHECK_EQ(Sc61860Lcd::pc1403().columnOffset(7, 0), 0x2D);
    CHECK_EQ(Sc61860Lcd::pc1403().columnOffset(10, 0), 0x1E);
    CHECK_EQ(Sc61860Lcd::pc1403().columnOffset(13, 0), 0x6C);
    CHECK_EQ(Sc61860Lcd::pc1403().columnOffset(16, 4), 0x77);
    CHECK_EQ(Sc61860Lcd::pc1403().columnOffset(24, 4), 0x40);
}

TEST(board1403_display_frame) {
    Board b = c1403::test::boardOf(c1403::kPc1403H);
    // 'A' in position 2, left to right 7C 12 11 12 7C (the ROM's glyph), DIS on.
    const std::uint8_t a[5] = {0x7C, 0x12, 0x11, 0x12, 0x7C};
    for (int c = 0; c < 5; ++c) b.write(static_cast<std::uint16_t>(0x3000 + Sc61860Lcd::pc1403().columnOffset(2, c)), a[c]);
    b.write(0x303D, 0x40);   // CAL
    b.outC(0x01);
    const auto out = b.readDisplay();
    const auto& f = std::get<calcu::machine::DotMatrixFrame>(out.frame);
    CHECK_EQ(f.width, 120);
    CHECK_EQ(f.height, 7);
    CHECK_EQ(f.dots[static_cast<std::size_t>(2 * f.width + 5)], 1);   // row 2 (bit 2 of 7C), x 5
    CHECK_EQ(f.dots[static_cast<std::size_t>(0 * f.width + 5)], 0);
    bool cal = false;
    for (const auto& i : out.indicators)
        if (i.name == "CAL") cal = i.on;
    CHECK(cal);
}

TEST(board1403_key_matrix) {
    Board b = c1403::test::boardOf(c1403::kPc1403H);
    auto& k = b.keyboard();
    CHECK(k.press("enter", true));    // IA4 x IA8
    b.outA(0x08);                     // drive IA4
    CHECK_EQ(b.inA(), 0x88);
    b.outA(0x80);                     // drive IA8: the key joins IA4 back
    CHECK_EQ(b.inA(), 0x88);
    k.press("enter", false);
    CHECK(k.press("7", true));        // KO1 x IA1
    b.outA(0x00);
    b.write(0x3E00, 0x01);
    CHECK_EQ(b.inA(), 0x01);
    b.write(0x3E00, 0x02);
    CHECK_EQ(b.inA(), 0x00);
    CHECK(!k.press("nosuchkey", true));
    // The power switch ON: driving IA7 leaves IA8 low.
    b.outA(0x40);
    k.press("7", false);
    CHECK_EQ(b.inA(), 0x40);
    CHECK(k.press("brk", true));
    CHECK_EQ(b.testInputs(), 0x08);
}

namespace {

// A device that records what it sees and drives what the test sets.
struct ScriptedDevice final : c1403::Port11Device {
    c1403::Port11Lines seen;
    std::uint64_t at = 0;
    int updates = 0;
    bool ackOut = false;
    std::uint8_t dataOut = 0;
    void update(const c1403::Port11Lines& l, std::uint64_t cycle) override {
        seen = l;
        at = cycle;
        ++updates;
    }
    bool ack() const override { return ackOut; }
    std::uint8_t data() const override { return dataOut; }
};

} // namespace

TEST(board1403_port11_lines) {
    Board b = c1403::test::boardOf(c1403::kPc1403H);
    // No device: ACK low, the pins are what the EXT latch drives.
    CHECK_EQ(b.read(0x3C00) & 0x80, 0);
    b.write(0x3A00, c1403::kDout);
    CHECK_EQ(b.inB() & 0xF0, c1403::kDout << 4);
    b.write(0x3A00, 0);
    ScriptedDevice d;
    b.plugPort11(&d);
    // The computer's lines reach the device: BUSY (FO b2), XOUT (control
    // port b4-b6 = 001), the data lines (3A00 b0-b3).
    b.outF(0x04);
    CHECK(d.seen.busy);
    b.outC(0x10);
    CHECK(d.seen.xout);
    b.outC(0x30);
    CHECK(!d.seen.xout);
    b.write(0x3A00, c1403::kIo1 | c1403::kDin);
    CHECK_EQ(d.seen.data, c1403::kIo1 | c1403::kDin);
    b.write(0x3A00, 0);
    // The device's: ACK at 3C00 b7 (the bank in the low nibble kept), its data
    // lines at IB b4-b7, ORed with the IB latch.
    d.ackOut = true;
    d.dataOut = c1403::kIo2 | c1403::kDout;
    CHECK_EQ(b.read(0x3C00), 0x88);
    b.outB(0x01);
    CHECK_EQ(b.inB(), 0x01 | ((c1403::kIo2 | c1403::kDout) << 4));
    // On the board's clock.
    b.elapse(1000);
    b.outF(0x00);
    CHECK_EQ(d.at, b.clock());
    // A second device: ACK and the data lines are the wired-OR of both.
    ScriptedDevice e;
    b.plugPort11(&e);
    d.ackOut = false;
    d.dataOut = c1403::kIo1;
    e.dataOut = c1403::kDin;
    CHECK_EQ(b.read(0x3C00) & 0x80, 0);
    e.ackOut = true;
    CHECK_EQ(b.read(0x3C00) & 0x80, 0x80);
    b.outB(0x00);
    CHECK_EQ(b.inB() & 0xF0, (c1403::kIo1 | c1403::kDin) << 4);
    b.outF(0x04);
    CHECK(d.seen.busy && e.seen.busy);
    // Unplugged: the other alone, then idle again.
    b.unplugPort11(&e);
    CHECK_EQ(b.read(0x3C00) & 0x80, 0);
    CHECK_EQ(b.inB() & 0xF0, c1403::kIo1 << 4);
    b.unplugPort11(&d);
    CHECK_EQ(b.read(0x3C00) & 0x80, 0);
    CHECK_EQ(b.inB() & 0xF0, 0);
}

// A reset clears port F, and with it the lines it drives: BUSY and DOUT of the
// models without a gate array.
TEST(board1401_reset_clears_the_port11_lines) {
    for (const char* model : {c1403::kPc1401, c1403::kPc1402, c1403::kPc1421, c1403::kPc1261}) {
        Board b = c1403::test::boardOf(model);
        ScriptedDevice d;
        b.plugPort11(&d);
        b.outC(0x10);
        b.outF(0x03);
        CHECK(d.seen.busy && d.seen.xout);
        CHECK_EQ(d.seen.data, c1403::kDout);
        b.reset();
        CHECK(!d.seen.busy && !d.seen.xout);
        CHECK_EQ(d.seen.data, 0);
        b.unplugPort11(&d);
    }
}

// OUT5 (3E00 b7) reads back on IA8, as the ROM's start-up test (0F3B)
// expects of every PC-1403; the strobes KO1-KO7 do not.
TEST(board1403_out5_reaches_ia8) {
    Board b = c1403::test::boardOf(c1403::kPc1403H);
    b.outA(0x00);
    b.write(0x3E00, 0x80);
    CHECK_EQ(b.inA() & 0x80, 0x80);
    b.write(0x3E00, 0x7F);
    CHECK_EQ(b.inA() & 0x80, 0x00);
    b.write(0x3E00, 0x00);
    CHECK_EQ(b.inA(), 0x00);
}

// The PC-1401's 4 KB at 3800-47FF, the PC-1402's 10 KB from 2000; nothing
// at 2000 on the PC-1401, so the ROM's probe finds 3800; the display RAM at
// 6000 with an image at 7000; the BASIC ROM at 8000, not writable.
TEST(board1401_ram_display_and_rom) {
    Board b = c1403::test::boardOf(c1403::kPc1401);
    std::vector<std::uint8_t> basic(0x8000, 0x5A);
    c1403::test::loadRoms(b, {{}, basic});
    b.write(0x3800, 0x11);
    b.write(0x47FF, 0x22);
    CHECK_EQ(b.read(0x3800), 0x11);
    CHECK_EQ(b.read(0x47FF), 0x22);
    b.write(0x2000, 0x33);
    CHECK_EQ(b.read(0x2000), Board::kOpenBus);
    CHECK_EQ(b.read(0x4800), Board::kOpenBus);
    CHECK(!b.writable(0x37FF));
    b.write(0x603D, 0x40);
    CHECK_EQ(b.read(0x603D), 0x40);
    CHECK_EQ(b.read(0x703D), 0x40);
    CHECK_EQ(b.read(0x8000), 0x5A);
    b.write(0x8000, 0x00);
    CHECK_EQ(b.read(0x8000), 0x5A);
    CHECK(!b.writable(0x8000));
    CHECK_EQ(b.banks(), 0);
    Board large = c1403::test::boardOf(c1403::kPc1402);
    large.write(0x2000, 0x44);
    CHECK_EQ(large.read(0x2000), 0x44);
}

// 16 characters: 1-8 ascending from 6000, 9-16 descending from 6067.
TEST(board1401_display_frame) {
    CHECK_EQ(Sc61860Lcd::pc1401().columnOffset(1, 0), 0x00);
    CHECK_EQ(Sc61860Lcd::pc1401().columnOffset(8, 4), 0x27);
    CHECK_EQ(Sc61860Lcd::pc1401().columnOffset(9, 0), 0x67);
    CHECK_EQ(Sc61860Lcd::pc1401().columnOffset(16, 4), 0x40);
    Board b = c1403::test::boardOf(c1403::kPc1401);
    b.write(0x6067, 0x7F);   // position 9, its left column
    b.write(0x603C, 0x08);   // STAT
    b.outC(0x01);
    const auto out = b.readDisplay();
    const auto& f = std::get<calcu::machine::DotMatrixFrame>(out.frame);
    CHECK_EQ(f.width, 80);
    CHECK_EQ(f.dots[static_cast<std::size_t>(6 * f.width + 40)], 1);
    bool stat = false, sml = false;
    for (const auto& i : out.indicators) {
        if (i.name == "STAT") stat = i.on;
        if (i.name == "SML") sml = true;
    }
    CHECK(stat);
    CHECK(!sml);
}

// Phase-2 keys on IB1-IB6, phase-1 keys between IA lines; the POWER switch at
// OFF makes IB1 read high, ACK and DIN come in on IB7 and IB8.
TEST(board1401_key_matrix_and_power_switch) {
    Board b = c1403::test::boardOf(c1403::kPc1401);
    auto& k = b.keyboard();
    CHECK(!k.press("sml", true));
    CHECK(k.press("cal", true));      // IB1 x IA5
    b.outB(0x01);
    CHECK_EQ(b.inA(), 0x10);
    b.outB(0x02);
    CHECK_EQ(b.inA(), 0x00);
    k.press("cal", false);
    CHECK(k.press("0", true));        // IA7 x IA8
    b.outB(0x00);
    b.outA(0x40);
    CHECK_EQ(b.inA(), 0xC0);
    k.press("0", false);
    b.outB(0xC0);
    CHECK_EQ(b.inB() & 0x01, 0x00);
    k.setPowerSwitchOff(true);
    CHECK_EQ(b.inB() & 0x01, 0x01);
    CHECK_EQ(b.inB() & 0xC0, 0x00);   // no device: ACK and DIN low, whatever the latch
}

// The PC-1421: the PC-1401's RAM at 3800 and its clock of 768 kHz / 3; its
// financial keys where the PC-1401 has its function keys (IB4-IB6), the
// shared keys where the PC-1401 has them; its symbols those of its glass.
TEST(board1421_ram_keys_and_symbols) {
    Board b = c1403::test::boardOf(c1403::kPc1421);
    CHECK(b.ram(0x3800) && !b.ram(0x37FF));
    CHECK_EQ(b.cyclesPerSecond(), 256'000u);
    b.write(0x3800, 0x11);
    CHECK_EQ(b.read(0x3800), 0x11);
    CHECK_EQ(b.read(0x2000), Board::kOpenBus);
    auto& k = b.keyboard();
    CHECK(!k.press("sin", true));
    CHECK(!k.press("lpar", true));
    struct Key {
        const char* name;
        std::uint8_t strobe, ia;
    };
    for (const Key& key : {Key{"sqrt", 0x08, 0x01}, Key{"cst", 0x08, 0x20}, Key{"pct", 0x10, 0x01},
                           Key{"fin-n", 0x10, 0x20}, Key{"cfi", 0x20, 0x02}, Key{"comp", 0x20, 0x20},
                           Key{"rm", 0x20, 0x80}, Key{"mplus", 0x10, 0x80}, Key{"cal", 0x01, 0x10}}) {
        CHECK(k.press(key.name, true));
        b.outA(0x00);
        b.outB(key.strobe);
        CHECK_EQ(b.inA(), key.ia);
        k.press(key.name, false);
    }
    b.write(0x603C, 0x08);   // RUN
    b.write(0x603D, 0x22);   // DEF, and FIN at the PC-1401's RUN
    b.write(0x607C, 0x28);   // INT with the sum sign
    b.outC(0x01);
    CHECK_EQ(c1403::test::litIndicators(b.readDisplay()), std::string("RUN DEF FIN INT SUM"));
}

// BANK R picks one of eight banks at 4000-7FFF with its low three bits; the
// registers are write-only.
TEST(board1360_bank_register) {
    Board b = c1403::test::boardOf(c1403::kPc1360);
    std::vector<std::uint8_t> cpu(0x2000, 0);
    std::vector<std::uint8_t> banks[8];
    for (int i = 0; i < 8; ++i) banks[i].assign(Board::kBankSize, static_cast<std::uint8_t>(0xA0 + i));
    c1403::test::loadRoms(b, {cpu, banks[0], banks[1], banks[2], banks[3], banks[4], banks[5], banks[6], banks[7]});
    b.write(0x3400, 0x05);
    CHECK_EQ(b.read(0x4000), 0xA5);
    CHECK_EQ(b.bankLatch(), 0x05);
    b.write(0x35FF, 0x0F);   // anywhere in the block, three bits of four
    CHECK_EQ(b.read(0x7FFF), 0xA7);
    CHECK_EQ(b.peek(0x4000, 0x02), 0xA2);   // the debugger's banked peek
    CHECK_EQ(b.read(0x3400), Board::kOpenBus);
}

// With SLOT 04 the selected card fills 8000-FFFF, repeating; port F b2
// selects slot 2, here empty: the open bus.
TEST(board1360_card_banked) {
    Board b = c1403::test::boardOf(c1403::kPc1360);
    CHECK(b.cardSlots()->setCard(0, std::vector<std::uint8_t>(0x2000, 0)));
    b.coldStart();
    CHECK_EQ(b.reg(c1403::BoardSpec::Register::Slot), c1403::RamCards::kSlotBanked);
    b.write(0xE123, 0x5A);
    CHECK_EQ(b.read(0x8123), 0x5A);
    CHECK_EQ(b.read(0xA123), 0x5A);
    CHECK(b.ram(0x8000));
    CHECK_EQ(b.cardSlots()->cardsStart(), 0xE000u);   // the repeats below it are no card of their own
    b.outF(0x04);
    CHECK(b.cards().c1());
    CHECK_EQ(b.read(0xE123), Board::kOpenBus);
    CHECK(!b.ram(0xE123));
    CHECK_EQ(b.cardSlots()->cardsStart(), 0x10000u);
    b.write(0xE123, 0x11);   // nowhere
    b.outF(0x00);
    CHECK_EQ(b.read(0xE123), 0x5A);
}

// With SLOT 08-0B slot 2's card sits at the top in a window of 2 << n KB
// and slot 1's just below it; 0A: an 8 KB window, E000-FFFF.
TEST(board1360_cards_stacked) {
    Board b = c1403::test::boardOf(c1403::kPc1360);
    CHECK(b.cardSlots()->setCard(0, std::vector<std::uint8_t>(0x2000, 0)));
    CHECK(b.cardSlots()->setCard(1, std::vector<std::uint8_t>(0x2000, 0)));
    b.coldStart();
    b.outF(0x00);
    b.write(0x8000, 0x01);   // slot 1, banked
    b.outF(0x04);
    b.write(0x8000, 0x02);   // slot 2, banked
    b.write(0x3C00, 0x0A);
    CHECK_EQ(b.read(0xE000), 0x02);
    CHECK_EQ(b.read(0xC000), 0x01);
    CHECK_EQ(b.read(0xBFFF), Board::kOpenBus);
    CHECK_EQ(b.cardSlots()->cardsStart(), 0xC000u);
}

// The PC-1475: two drivers, the lower row of a driver at 40; the low-battery
// latch reads as never low; the gate array's switches take a write.
TEST(board1475_display_ram_and_latches) {
    Board b = c1403::test::boardOf(c1403::kPc1475);
    b.write(0x2A05, 0x3C);
    CHECK_EQ(b.read(0x2B05), 0x3C);
    CHECK_EQ(b.read(0x2AC0), Board::kOpenBus);
    CHECK_EQ(b.read(0x2C05), Board::kOpenBus);
    const Sc61860Lcd::Panel& p = Sc61860Lcd::pc1475();
    CHECK_EQ(p.frameWidth(), 120);
    CHECK_EQ(p.frameHeight(), 14);
    CHECK_EQ(p.dot(61, 8).offset, 0xC0 + 0x40 + 1);
    CHECK_EQ(p.dot(61, 8).bit, 1);
    b.write(0x2E00, 0x01);
    b.write(0x3200, 0x03);
    CHECK_EQ(b.read(0x3000), 0x00);
    CHECK_EQ(b.read(0x31FF), 0x00);
    CHECK_EQ(b.read(0x3200), Board::kOpenBus);
}

// Five drivers of 192 bytes, each again 256 bytes higher; past 192 bytes
// the open bus. Dot (x, y): driver x / 30, rows 1-4 at 00, 40, 1E, 5E.
TEST(board1360_display_ram) {
    Board b = c1403::test::boardOf(c1403::kPc1360);
    b.write(0x2A05, 0x3C);
    CHECK_EQ(b.read(0x2B05), 0x3C);
    CHECK_EQ(b.read(0x2AC0), Board::kOpenBus);
    const Sc61860Lcd::Panel& p = Sc61860Lcd::pc1360();
    CHECK_EQ(p.frameWidth(), 150);
    CHECK_EQ(p.frameHeight(), 32);
    CHECK_EQ(p.dot(0, 0).offset, 0x00);
    CHECK_EQ(p.dot(31, 9).offset, 0xC0 + 0x40 + 1);
    CHECK_EQ(p.dot(31, 9).bit, 1);
    CHECK_EQ(p.dot(0, 16).offset, 0x1E);
    CHECK_EQ(p.dot(149, 31).offset, 4 * 0xC0 + 0x5E + 29);
}

// The PC-1360's keys: a phase-2 key between the KS line KEY drives and an IA
// line, the export jumper KS8 to IA7; no OFF key: the POWER switch at OFF
// joins IA7 and IA8, as the PC-1403's.
TEST(board1360_key_matrix_and_power_switch) {
    Board b = c1403::test::boardOf(c1403::kPc1360);
    auto& k = b.keyboard();
    CHECK(!k.press("off", true));
    CHECK(k.press("q", true));        // KS2 x IA7
    b.outA(0x00);
    b.write(0x3E00, 0x02);
    CHECK_EQ(b.inA(), 0x40);
    b.write(0x3E00, 0x03);
    CHECK_EQ(b.inA(), 0x00);
    k.press("q", false);
    b.write(0x3E00, 0x08);            // KS8: the jumper
    CHECK_EQ(b.inA(), 0x40);
    b.write(0x3E00, 0x00);
    b.outA(0x40);                     // drive IA7: IA8 low while the switch is ON
    CHECK_EQ(b.inA(), 0x40);
    k.setPowerSwitchOff(true);
    CHECK_EQ(b.inA(), 0xC0);
}

// The PC-1460: its banks at the latch values 00-03, its RAM a card at the
// top with images below; nothing there without one. A cold start leaves the
// card's bytes.
TEST(board1460_banks_and_card) {
    Board b = c1403::test::boardOf(c1403::kPc1460);
    std::vector<std::uint8_t> cpu(0x2000, 0);
    std::vector<std::uint8_t> banks[4];
    for (int i = 0; i < 4; ++i) banks[i].assign(Board::kBankSize, static_cast<std::uint8_t>(0xA0 + i));
    c1403::test::loadRoms(b, {cpu, banks[0], banks[1], banks[2], banks[3]});
    b.coldStart();
    CHECK_EQ(b.firstBankLatch(), 0x00);
    for (std::uint8_t i = 0; i < 4; ++i) {
        b.write(0x3C00, i);
        CHECK_EQ(b.read(0x4000), 0xA0 + i);
        CHECK_EQ(b.bankLatch(), i);
    }
    CHECK_EQ(b.peek(0x4000, 1), 0xA1);
    CHECK(b.cardSlots() != nullptr);
    CHECK(!b.ram(0x8000));
    CHECK(!b.writable(0xFFFF));
    b.write(0xFFFF, 0x11);
    CHECK_EQ(b.read(0xFFFF), Board::kOpenBus);
    CHECK_EQ(b.cardSlots()->cardsStart(), 0x10000u);
    CHECK(!b.cardSlots()->setCard(1, std::vector<std::uint8_t>(0x800, 0)));
    CHECK(!b.cardSlots()->setCard(0, std::vector<std::uint8_t>(0xC00, 0)));
    CHECK(b.cardSlots()->setCard(0, std::vector<std::uint8_t>(0x800, 0)));
    CHECK_EQ(b.cardSlots()->cardsStart(), 0xF800u);
    const std::uint64_t before = b.cardSlots()->cardRevision(0);
    b.write(0xF801, 0x5A);
    CHECK(b.cardSlots()->cardRevision(0) != before);
    CHECK_EQ(b.read(0x8001), 0x5A);
    b.coldStart();
    CHECK_EQ(b.read(0xF801), 0x5A);
    const std::vector<std::uint8_t> taken = b.cardSlots()->takeCard(0);
    CHECK_EQ(taken[1], 0x5A);
    CHECK(b.cardSlots()->card(0).empty());
    Board fixed = c1403::test::boardOf(c1403::kPc1403H);
    CHECK(fixed.cardSlots() == nullptr);
}

// The PC-1350: its own 4 KB at 6000; a card of 16 KB from 2000, one of 8 KB
// at 4000 with its image below; no other size. A cold start leaves the card.
TEST(board1350_addresses_and_card) {
    Board b = c1403::test::boardOf(c1403::kPc1350);
    std::vector<std::uint8_t> cpu(0x2000, 0), basic(0x8000, 0);
    basic.front() = 0x11;
    basic.back() = 0x22;
    c1403::test::loadRoms(b, {cpu, basic});
    CHECK_EQ(b.read(0x8000), 0x11);
    CHECK_EQ(b.read(0xFFFF), 0x22);
    CHECK(!b.writable(0x8000));
    b.write(0x8000, 0x33);
    CHECK_EQ(b.read(0x8000), 0x11);
    CHECK_EQ(b.banks(), 0);
    CHECK(b.cardSlots() != nullptr);
    // Without a card.
    CHECK_EQ(b.cardSlots()->cardsStart(), 0x6000u);
    CHECK(b.ram(0x6000) && b.ram(0x6FFF) && !b.ram(0x5FFF) && !b.ram(0x2000) && !b.ram(0x7000));
    b.write(0x5FFF, 0x44);
    CHECK_EQ(b.read(0x5FFF), Board::kOpenBus);
    b.write(0x6000, 0x55);
    CHECK_EQ(b.read(0x6000), 0x55);
    for (const std::size_t size : {0x800u, 0x1000u, 0x8000u}) CHECK(!b.cardSlots()->setCard(0, std::vector<std::uint8_t>(size, 0)));
    CHECK(!b.cardSlots()->setCard(1, std::vector<std::uint8_t>(0x2000, 0)));
    // 8 KB, twice.
    CHECK(b.cardSlots()->setCard(0, std::vector<std::uint8_t>(0x2000, 0)));
    CHECK_EQ(b.cardSlots()->cardsStart(), 0x4000u);
    b.write(0x4001, 0x66);
    CHECK_EQ(b.read(0x2001), 0x66);
    // 16 KB, once.
    CHECK(b.cardSlots()->setCard(0, std::vector<std::uint8_t>(0x4000, 0)));
    CHECK_EQ(b.cardSlots()->cardsStart(), 0x2000u);
    const std::uint64_t before = b.cardSlots()->cardRevision(0);
    b.write(0x2001, 0x77);
    CHECK(b.cardSlots()->cardRevision(0) != before);
    CHECK_EQ(b.read(0x4001), 0x00);
    b.coldStart();
    CHECK_EQ(b.read(0x2001), 0x77);
    CHECK_EQ(b.read(0x6000), 0x00);
    const std::vector<std::uint8_t> out = b.cardSlots()->takeCard(0);
    CHECK_EQ(out[1], 0x77);
    CHECK(b.cardSlots()->card(0).empty());
}

// Its display: the PC-1360's dots from the five drivers at 7000, 7200 ...
// 7800, each again 100 higher; its own symbols in 783C.
TEST(board1350_display) {
    Board b = c1403::test::boardOf(c1403::kPc1350);
    b.outC(0x01);
    struct At {
        std::uint16_t address;
        int x, y;
    };
    for (const At& c : {At{0x7000, 0, 0}, At{0x7040, 0, 8}, At{0x701E, 0, 16}, At{0x705E, 0, 24}, At{0x7200, 30, 0},
                        At{0x787B, 149, 24}}) {
        b.write(c.address, 0x01);
        CHECK_EQ(b.read(static_cast<std::uint16_t>(c.address + 0x100)), 0x01);
        const auto out = b.readDisplay();
        const auto& f = std::get<calcu::machine::DotMatrixFrame>(out.frame);
        CHECK_EQ(f.width, 150);
        CHECK_EQ(f.height, 32);
        CHECK_EQ(f.dots[static_cast<std::size_t>(c.y * f.width + c.x)], 1);
        b.write(c.address, 0x00);
    }
    CHECK_EQ(b.read(0x70C0), Board::kOpenBus);
    CHECK_EQ(b.read(0x7A00), Board::kOpenBus);
    const char* const names[] = {"SHIFT", "DEF", "PRINT", "RSV", "RUN", "PRO", "KANA", "SML"};
    for (int bit = 0; bit < 8; ++bit) {
        b.write(0x783C, static_cast<std::uint8_t>(1 << bit));
        CHECK_EQ(c1403::test::litIndicators(b.readDisplay()), std::string(names[bit]));
    }
}

// Its keys: a strobe is a bit of 7E00; the export link joins KO7 and IA8
// while it is closed; the POWER switch at OFF joins IA7 and IA8.
TEST(board1350_key_matrix_link_and_power_switch) {
    Board b = c1403::test::boardOf(c1403::kPc1350);
    auto& k = b.keyboard();
    CHECK(k.press("q", true));   // KO2 x IA7
    b.outA(0x00);
    b.write(0x7E00, 0x02);
    CHECK_EQ(b.inA(), 0x40);
    b.write(0x7E00, 0x04);
    CHECK_EQ(b.inA(), 0x00);
    k.press("q", false);
    CHECK(k.press("y", true));   // IA1 x IA7
    b.outA(0x01);
    CHECK_EQ(b.inA(), 0x41);
    k.press("y", false);
    b.outA(0x00);
    b.write(0x7E00, 0x40);       // KO7
    CHECK_EQ(b.inA(), 0x80);
    k.setJumper(false);
    CHECK_EQ(b.inA(), 0x00);
    b.write(0x7E00, 0x00);
    b.outA(0x40);
    CHECK_EQ(b.inA(), 0x40);
    k.setPowerSwitchOff(true);
    CHECK_EQ(b.inA(), 0xC0);
}

// The PC-1261: RAM at 4000-67FF, the two display controllers at 2000 and
// 2800 with their images at 3000 and 3800, the BASIC ROM at 8000.
TEST(board1261_addresses) {
    Board b = c1403::test::boardOf(c1403::kPc1261);
    std::vector<std::uint8_t> cpu(0x2000, 0), basic(0x8000, 0);
    basic.front() = 0x11;
    basic.back() = 0x22;
    c1403::test::loadRoms(b, {cpu, basic});
    CHECK_EQ(b.read(0x8000), 0x11);
    CHECK_EQ(b.read(0xFFFF), 0x22);
    CHECK(!b.writable(0x8000));
    b.write(0x4000, 0x33);
    b.write(0x67FF, 0x44);
    CHECK_EQ(b.read(0x4000), 0x33);
    CHECK_EQ(b.read(0x67FF), 0x44);
    CHECK(b.ram(0x67FF) && !b.ram(0x6800) && !b.ram(0x3FFF));
    CHECK_EQ(b.read(0x6800), Board::kOpenBus);
    b.write(0x20BF, 0x55);
    b.write(0x28BF, 0x66);
    CHECK_EQ(b.read(0x30BF), 0x55);
    CHECK_EQ(b.read(0x38BF), 0x66);
    CHECK(!b.writable(0x20C0));
    CHECK_EQ(b.banks(), 0);
    CHECK(b.cardSlots() == nullptr);
    b.coldStart();
    CHECK_EQ(b.read(0x4000), 0x00);
    CHECK_EQ(b.read(0x20BF), 0x00);
}

// Two lines of 24 characters over both controllers, and the symbols.
TEST(board1261_display_frame) {
    Board b = c1403::test::boardOf(c1403::kPc1261);
    struct At {
        std::uint16_t address;
        int x, y;
    };
    const At columns[] = {{0x2000, 0, 0},  {0x203B, 59, 0}, {0x2800, 60, 0}, {0x283B, 119, 0},
                          {0x2040, 0, 7},  {0x207B, 59, 7}, {0x2840, 60, 7}, {0x287B, 119, 7}};
    b.outC(0x01);
    for (const At& c : columns) {
        b.write(c.address, 0x41);   // the top and the bottom dot
        const auto out = b.readDisplay();
        const auto& f = std::get<calcu::machine::DotMatrixFrame>(out.frame);
        CHECK_EQ(f.width, 120);
        CHECK_EQ(f.height, 14);
        int lit = 0;
        for (const auto d : f.dots) lit += d;
        CHECK_EQ(lit, 2);
        CHECK_EQ(f.dots[static_cast<std::size_t>(c.y * f.width + c.x)], 1);
        CHECK_EQ(f.dots[static_cast<std::size_t>((c.y + 6) * f.width + c.x)], 1);
        b.write(c.address, 0x00);
    }
    b.write(0x203C, 0x02);
    b.write(0x203D, 0x60);
    b.write(0x207C, 0x24);
    CHECK_EQ(c1403::test::litIndicators(b.readDisplay()), std::string("PRO SHIFT DEF GRAD ERROR"));
}

// The slide switch joins IB4 with IB1 at RSV, IB2 at PRO, IA8 at OFF, with
// nothing at RUN; the export model's strap joins IB4 with IB3.
TEST(board1261_slide_switch_and_strap) {
    Board b = c1403::test::boardOf(c1403::kPc1261);
    auto& k = b.keyboard();
    const auto ib4 = [&](std::uint8_t strobe) {
        b.outB(strobe);
        return (b.inB() & 0x08) != 0;
    };
    const auto seen = [&] { return std::vector<bool>{ib4(0x01), ib4(0x02), ib4(0x04)}; };
    CHECK((seen() == std::vector<bool>{false, false, true}));   // a new machine: RUN
    CHECK(k.press("pro", true));
    CHECK(k.press("pro", false));                               // the slide stays there
    CHECK((seen() == std::vector<bool>{false, true, true}));
    k.press("rsv", true);
    CHECK((seen() == std::vector<bool>{true, false, true}));
    k.press("run", true);
    CHECK((seen() == std::vector<bool>{false, false, true}));
    // MODE: RUN and PRO in turn, shifted RSV, from there RUN.
    k.modeKey(false);
    CHECK((seen() == std::vector<bool>{false, true, true}));
    k.modeKey(false);
    CHECK((seen() == std::vector<bool>{false, false, true}));
    k.modeKey(true);
    CHECK((seen() == std::vector<bool>{true, false, true}));
    k.modeKey(false);
    CHECK((seen() == std::vector<bool>{false, false, true}));
    CHECK(!k.anyHeld());
    b.outB(0x08);
    CHECK_EQ(b.inA(), 0x00);
    k.setPowerSwitchOff(true);
    CHECK_EQ(b.inA(), 0x80);
    CHECK((seen() == std::vector<bool>{false, false, true}));
    k.modeKey(false);   // nothing at OFF
    k.setPowerSwitchOff(false);
    CHECK((seen() == std::vector<bool>{false, false, true}));
}
