// Board B without ROMs: address decoding, the bank latch, the LCD mapping and
// the key matrix.

#include <cstdint>

#include "Board1403/Board1403.hpp"
#include "TestHarness.hpp"

using c1403::Board1403;
using c1403::Lcd1403;

TEST(board1403_ram_and_open_bus) {
    Board1403 b(0x8000);
    b.write(0x8000, 0x11);
    b.write(0xFFFF, 0x22);
    CHECK_EQ(b.read(0x8000), 0x11);
    CHECK_EQ(b.read(0xFFFF), 0x22);
    CHECK_EQ(b.read(0x2000), Board1403::kOpenBus);
    // The PC-1403's 8 KB: E000-FFFF with images at 8000, A000, C000 (A13-A15
    // not at the RAM): Exxx is 8xxx, Axxx, Cxxx and Fxxx is 9xxx, Bxxx, Dxxx.
    Board1403 small(0x2000);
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
    Board1403 b(0x8000);
    std::vector<std::uint8_t> banks[4];
    for (int i = 0; i < 4; ++i) banks[i].assign(Board1403::kBankSize, static_cast<std::uint8_t>(0xA0 + i));
    b.loadRoms({}, {banks[0], banks[1], banks[2], banks[3]});
    b.write(0x3C00, 0x0A);
    CHECK_EQ(b.read(0x4000), 0xA2);
    CHECK_EQ(b.read(0x3C00), 0x0A);
    CHECK_EQ(b.read(0x3DFF), 0x0A);   // the whole 512-byte block
    b.write(0x3C00, 0x0B);
    CHECK_EQ(b.read(0x7FFF), 0xA3);
}

TEST(board1403_display_ram_and_image) {
    Board1403 b(0x8000);
    b.write(0x3000, 0x7C);
    CHECK_EQ(b.read(0x3100), 0x7C);   // image at 3100
    CHECK_EQ(Lcd1403::columnOffset(1, 0), 0x00);
    CHECK_EQ(Lcd1403::columnOffset(7, 0), 0x2D);
    CHECK_EQ(Lcd1403::columnOffset(10, 0), 0x1E);
    CHECK_EQ(Lcd1403::columnOffset(13, 0), 0x6C);
    CHECK_EQ(Lcd1403::columnOffset(16, 4), 0x77);
    CHECK_EQ(Lcd1403::columnOffset(24, 4), 0x40);
}

TEST(board1403_display_frame) {
    Board1403 b(0x8000);
    // 'A' in position 2, left to right 7C 12 11 12 7C (the ROM's glyph), DIS on.
    const std::uint8_t a[5] = {0x7C, 0x12, 0x11, 0x12, 0x7C};
    for (int c = 0; c < 5; ++c) b.write(static_cast<std::uint16_t>(0x3000 + Lcd1403::columnOffset(2, c)), a[c]);
    b.write(0x303D, 0x40);   // CAL
    b.outC(0x01);
    const auto out = b.lcd().output();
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
    Board1403 b(0x8000);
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
