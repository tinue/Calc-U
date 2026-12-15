// The SC61860 core on a flat bus: instruction groups, flags, block lengths,
// cycles taken and not taken, LOOP, CASE1/CASE2, DATA, the timers and halt.

#include <cstdint>
#include <vector>

#include "CPU/Sc61860.hpp"
#include "TestHarness.hpp"

using c1403::Sc61860;

namespace {

class FlatBus final : public c1403::Sc61860Bus {
public:
    std::uint8_t mem[65536]{};
    std::uint8_t ia = 0, test = 0, lastC = 0;
    bool held = false;
    std::uint8_t read(std::uint16_t a) override { return mem[a]; }
    void write(std::uint16_t a, std::uint8_t v) override { mem[a] = v; }
    std::uint8_t inA() override { return ia; }
    std::uint8_t inB() override { return 0; }
    void outC(std::uint8_t v) override { lastC = v; }
    std::uint8_t testInputs() override { return test; }
    bool keyHeld() override { return held; }
};

// Code at 8000, PC there, the stack at 5B.
struct Rig {
    FlatBus bus;
    Sc61860 cpu{bus, 256'000};
    explicit Rig(std::vector<std::uint8_t> code, std::uint16_t at = 0x8000) {
        for (std::size_t i = 0; i < code.size(); ++i) bus.mem[at + i] = code[i];
        cpu.reset();
        cpu.setPc(at);
        cpu.setR(0x5C);
    }
    int step() { return cpu.step(); }
    std::uint8_t a() const { return cpu.ram(Sc61860::kA); }
};

} // namespace

TEST(sc61860_load_immediates) {
    Rig r({0x00, 0x12, 0x01, 0x34, 0x02, 0x56, 0x03, 0x78});
    CHECK_EQ(r.step(), 4);
    r.step(), r.step(), r.step();
    CHECK_EQ(r.cpu.ram(Sc61860::kI), 0x12);
    CHECK_EQ(r.cpu.ram(Sc61860::kJ), 0x34);
    CHECK_EQ(r.cpu.ram(Sc61860::kA), 0x56);
    CHECK_EQ(r.cpu.ram(Sc61860::kB), 0x78);
}

TEST(sc61860_lp_and_lidp) {
    Rig r({0x85, 0x10, 0x12, 0x34});   // LP 05; LIDP 1234
    CHECK_EQ(r.step(), 2);
    CHECK_EQ(r.cpu.p(), 0x05);
    CHECK_EQ(r.step(), 8);
    CHECK_EQ(r.cpu.dp(), 0x1234);
}

TEST(sc61860_inc_dec_flags_and_q) {
    Rig r({0x02, 0xFF, 0x42, 0x43});   // LIA FF; INCA; DECA
    r.step();
    r.step();
    CHECK_EQ(r.a(), 0x00);
    CHECK(r.cpu.zero() && r.cpu.carry());
    CHECK_EQ(r.cpu.q(), Sc61860::kA);
    r.step();
    CHECK_EQ(r.a(), 0xFF);
    CHECK(!r.cpu.zero() && r.cpu.carry());
}

TEST(sc61860_add_subtract_compare) {
    Rig r({0x02, 0x80, 0x74, 0x90, 0x75, 0x20, 0x67, 0xF0});   // LIA 80; ADIA 90; SBIA 20; CPIA F0
    r.step();
    r.step();
    CHECK_EQ(r.a(), 0x10);
    CHECK(r.cpu.carry());
    r.step();
    CHECK_EQ(r.a(), 0xF0);
    CHECK(r.cpu.carry());   // a borrow
    r.step();
    CHECK(r.cpu.zero() && !r.cpu.carry());
}

TEST(sc61860_relative_jumps_cycles) {
    // 8000 JRZP +2 (Z=0: not taken), 8002 JRNZP +2 (taken, to 8005)
    Rig r({0x38, 0x02, 0x28, 0x02, 0x00, 0x00});
    r.cpu.setFlags(false, false);
    CHECK_EQ(r.step(), 4);
    CHECK_EQ(r.cpu.pc(), 0x8002);
    CHECK_EQ(r.step(), 7);
    CHECK_EQ(r.cpu.pc(), 0x8005);
}

TEST(sc61860_backward_jump_distance) {
    // JRNZM at 4177 with 07 goes to 4171, as in the PC-1403 ROM [ROM:pc1403/extrom0a.bin].
    Rig r({0x29, 0x07}, 0x4177);
    r.cpu.setFlags(false, false);
    r.step();
    CHECK_EQ(r.cpu.pc(), 0x4171);
}

TEST(sc61860_call_rtn_and_cal) {
    Rig r({0x78, 0x90, 0x00});   // CALL 9000
    r.bus.mem[0x9000] = 0x37;    // RTN
    CHECK_EQ(r.step(), 8);
    CHECK_EQ(r.cpu.pc(), 0x9000);
    CHECK_EQ(r.cpu.r(), 0x5A);
    CHECK_EQ(r.cpu.ram(0x5A), 0x03);   // low byte at the lower address
    CHECK_EQ(r.cpu.ram(0x5B), 0x80);
    CHECK_EQ(r.step(), 4);
    CHECK_EQ(r.cpu.pc(), 0x8003);
    Rig c({0xE1, 0x23});   // CAL 0123
    CHECK_EQ(c.step(), 7);
    CHECK_EQ(c.cpu.pc(), 0x0123);
}

TEST(sc61860_block_lengths_are_d_plus_one) {
    Rig r({0x1E});   // FILM
    r.cpu.setRam(Sc61860::kA, 0xAA);
    r.cpu.setRam(Sc61860::kI, 0x00);
    r.cpu.setP(0x10);
    CHECK_EQ(r.step(), 5);   // 5 + d
    CHECK_EQ(r.cpu.ram(0x10), 0xAA);
    CHECK_EQ(r.cpu.ram(0x11), 0x00);
    CHECK_EQ(r.cpu.p(), 0x11);
    Rig two({0x1E});
    two.cpu.setRam(Sc61860::kA, 0x55);
    two.cpu.setRam(Sc61860::kI, 0x01);
    two.cpu.setP(0x10);
    CHECK_EQ(two.step(), 6);
    CHECK_EQ(two.cpu.ram(0x11), 0x55);
}

TEST(sc61860_mvwd_255_moves_256_bytes) {
    Rig r({0x18});   // MVWD with I = FF: 256 bytes, P wraps in 7 bits
    for (int i = 0; i < 256; ++i) r.bus.mem[0xA000 + i] = static_cast<std::uint8_t>(i);
    r.cpu.setRam(Sc61860::kI, 0xFF);
    r.cpu.setDp(0xA000);
    r.cpu.setP(0x00);
    CHECK_EQ(r.step(), 5 + 4 * 255);
    CHECK_EQ(r.cpu.dp(), 0xA0FF);
}

TEST(sc61860_bcd_add_and_subtract) {
    Rig r({0x0C});   // ADN: A into one byte
    r.cpu.setRam(Sc61860::kI, 0);
    r.cpu.setRam(Sc61860::kA, 0x01);
    r.cpu.setRam(0x20, 0x99);
    r.cpu.setP(0x20);
    r.step();
    CHECK_EQ(r.cpu.ram(0x20), 0x00);
    CHECK(r.cpu.carry());
    CHECK_EQ(r.cpu.p(), 0x1F);
    // Non-decimal digits (PC-1403-Ref CPU/SC61860-Programmers-Model.md; unverified on hardware).
    Rig s({0x0D});   // SBN F0 - 10 = 80, carry
    s.cpu.setRam(Sc61860::kI, 0);
    s.cpu.setRam(Sc61860::kA, 0x10);
    s.cpu.setRam(0x20, 0xF0);
    s.cpu.setP(0x20);
    s.step();
    CHECK_EQ(s.cpu.ram(0x20), 0x80);
    CHECK(s.cpu.carry());
    Rig t({0x0D});   // SBN 10 - 0F = FB, no carry
    t.cpu.setRam(Sc61860::kI, 0);
    t.cpu.setRam(Sc61860::kA, 0x0F);
    t.cpu.setRam(0x20, 0x10);
    t.cpu.setP(0x20);
    t.step();
    CHECK_EQ(t.cpu.ram(0x20), 0xFB);
    CHECK(!t.cpu.carry());
}

TEST(sc61860_loop_pops_when_it_ends) {
    // LIA 01; PUSH; L: LOOP L (back 1): two passes, then the counter is gone.
    Rig r({0x02, 0x01, 0x34, 0x2F, 0x01});
    r.step();
    r.step();
    CHECK_EQ(r.cpu.r(), 0x5B);
    CHECK_EQ(r.step(), 10);   // 01 -> 00: back
    CHECK_EQ(r.cpu.pc(), 0x8003);
    CHECK_EQ(r.step(), 7);    // 00 -> FF: out, popped
    CHECK_EQ(r.cpu.pc(), 0x8005);
    CHECK_EQ(r.cpu.r(), 0x5C);
}

TEST(sc61860_case1_case2_calls_the_match) {
    // CASE1 2, ret 8100; CASE2 entries 05->9000, 07->9100, default 9200.
    Rig r({0x7A, 0x02, 0x81, 0x00, 0x69, 0x05, 0x90, 0x00, 0x07, 0x91, 0x00, 0x92, 0x00});
    r.cpu.setRam(Sc61860::kA, 0x07);
    CHECK_EQ(r.step(), 8);
    CHECK_EQ(r.step(), 5 + 7 * 2);
    CHECK_EQ(r.cpu.pc(), 0x9100);
    r.bus.mem[0x9100] = 0x37;
    r.step();
    CHECK_EQ(r.cpu.pc(), 0x8100);
    Rig d({0x7A, 0x01, 0x81, 0x00, 0x69, 0x05, 0x90, 0x00, 0x92, 0x00});
    d.cpu.setRam(Sc61860::kA, 0x06);
    d.step();
    d.step();
    CHECK_EQ(d.cpu.pc(), 0x9200);
}

TEST(sc61860_data_reads_the_mask_rom_and_keeps_ba) {
    Rig r({0x35});   // DATA with BA = 0010, I = 1
    std::vector<std::uint8_t> rom(0x2000, 0);
    rom[0x10] = 0xAB;
    rom[0x11] = 0xCD;
    r.cpu.loadRom(rom);
    r.cpu.setRam(Sc61860::kB, 0x00);
    r.cpu.setRam(Sc61860::kA, 0x10);
    r.cpu.setRam(Sc61860::kI, 0x01);
    r.cpu.setP(0x20);
    CHECK_EQ(r.step(), 11 + 4);
    CHECK_EQ(r.cpu.ram(0x20), 0xAB);
    CHECK_EQ(r.cpu.ram(0x21), 0xCD);
    CHECK_EQ(r.cpu.ram(Sc61860::kA), 0x10);   // BA as it was
    CHECK_EQ(r.cpu.ram(Sc61860::kB), 0x00);
    // Into A and B themselves, high byte first, as the PC-1360's ROM reads a word.
    Rig w({0x35});
    w.cpu.loadRom(rom);
    w.cpu.setRam(Sc61860::kB, 0x00);
    w.cpu.setRam(Sc61860::kA, 0x10);
    w.cpu.setRam(Sc61860::kI, 0x01);
    w.cpu.setP(Sc61860::kA);
    w.step();
    CHECK_EQ(w.cpu.ram(Sc61860::kA), 0xAB);
    CHECK_EQ(w.cpu.ram(Sc61860::kB), 0xCD);
    // LDD from the mask ROM gives its high address byte (PEEK on a PC-1403).
    Rig l({0x57});
    l.cpu.setDp(0x1234);
    l.step();
    CHECK_EQ(l.a(), 0x12);
}

TEST(sc61860_wait_cycles) {
    Rig r({0x4E, 0xFF});
    CHECK_EQ(r.step(), 6 + 255);
}

// The loop timed on a real PC-1403H (about 70 s) and PC-1401 (about 92 s):
// 256 x 256 x WAIT 255 = 17 828 869 cycles (PC-1403-Ref CPU/SC61860-Instruction-Set.md, Timing).
TEST(sc61860_measured_wait_loop_cycles) {
    Rig r({0x02, 0x00, 0x00, 0x00, 0x4E, 0xFF, 0x41, 0x29, 0x04, 0x43, 0x29, 0x09, 0x37});
    r.bus.mem[0x9000] = 0x00;
    // Return to 9000 (a 00 = LII 00 there marks the end).
    r.cpu.setR(0x5A);
    r.cpu.setRam(0x5A, 0x00);
    r.cpu.setRam(0x5B, 0x90);
    std::uint64_t cycles = 0;
    while (r.cpu.pc() != 0x9000) cycles += static_cast<std::uint64_t>(r.step());
    CHECK_EQ(cycles, 17'828'869u);
}

TEST(sc61860_test_reads_and_clears_the_timers) {
    // TEST 02 after 2 ms: Z = 0 once, then 1.
    Rig r({0x4E, 0xFF, 0x4E, 0xFF, 0x6B, 0x02, 0x6B, 0x02});
    r.step();
    r.step();   // 2 x 261 = 522 cycles > 512
    r.step();
    CHECK(!r.cpu.zero());
    r.step();
    CHECK(r.cpu.zero());
}

TEST(sc61860_halt_wakes_on_a_key) {
    // LIP 5F; ORIM 05; OUTC: control = 05 (display on, halt).
    Rig h({0x12, 0x5F, 0x61, 0x05, 0xDF, 0x00, 0x00});
    h.step();
    h.step();
    h.step();
    CHECK(h.cpu.halted());
    CHECK_EQ(h.bus.lastC, 0x05);
    const std::uint16_t pc = h.cpu.pc();
    h.step();
    CHECK(h.cpu.halted());
    CHECK_EQ(h.cpu.pc(), pc);
    h.bus.held = true;
    h.step();
    CHECK(!h.cpu.halted());
    CHECK(h.cpu.pc() != pc);
}

TEST(sc61860_halt_wakes_on_the_512ms_timer) {
    Rig h({0x12, 0x5F, 0x61, 0x04, 0xDF});
    h.step();
    h.step();
    h.step();
    std::uint64_t cycles = 0;
    while (h.cpu.halted() && cycles < 200'000) cycles += static_cast<std::uint64_t>(h.step());
    CHECK(!h.cpu.halted());
    CHECK(cycles <= 131'072);
}
