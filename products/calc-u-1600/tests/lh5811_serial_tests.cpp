// core/CPU/LH5811Serial.hpp: the PC-1500's tape transmitter and timer.
// Synthetic only: the machine-level CSAVE/CLOAD tests drive the real ROMs in
// pc1500_tape_tests.cpp / pc1600_tape_tests.cpp.
//
// Build & run: see tools/run_tests.sh
#include <cstdint>
#include <utility>
#include <vector>
#include "../core/CPU/LH5811Serial.hpp"
#include "TestHarness.hpp"

namespace {

// ── LH5811Serial ─────────────────────────────────────────────────────────

constexpr uint64_t kPhi = 1300000; // PC-1500: phi = the CPU clock

// SDO as a list of (level, cycles) runs over `cycles`.
std::vector<std::pair<bool, uint64_t>> sdoRuns(LH5811Serial& s, uint32_t cycles, uint32_t step = 7) {
    std::vector<std::pair<bool, uint64_t>> runs;
    for (uint32_t t = 0; t < cycles; t += step) {
        s.advance(step, [&](uint32_t n, bool level) {
            if (!runs.empty() && runs.back().first == level) runs.back().second += n;
            else runs.emplace_back(level, n);
        });
    }
    return runs;
}

// The serial clock comes out on CL0 only with G4 = 1, and restarts low on
// a divider reset: ÷4096 = low for 2048 phi, then high for 2048.
TEST(testSerialClockAndDividerReset) {
    LH5811Serial s(kPhi, kPhi);
    s.reset();
    s.writeG(0x07); // ÷4096, output inhibited
    auto ignore = [](uint32_t, bool) {};
    s.advance(3000, ignore);
    CHECK(!s.cl0());
    s.writeG(0x17); // + clock output
    CHECK(s.cl0()); // 3000 phi into the period: the high half
    s.resetDivider();
    CHECK(!s.cl0());
    s.advance(2047, ignore);
    CHECK(!s.cl0());
    s.advance(1, ignore);
    CHECK(s.cl0());
    s.advance(2048, ignore);
    CHECK(!s.cl0());
    s.writeG(0x1F); // external clock: CL0 isn't driven
    CHECK(!s.cl0());
}

// L sends start, 8 data bits LSB first, 2 stop bits; the start bit begins
// at the write, each serial clock rise ends a bit. TD comes once the
// second stop bit is done, and a byte written then follows without a gap.
TEST(testTransmitFrames) {
    LH5811Serial s(kPhi, kPhi);
    s.reset();
    s.writeG(0x17); // bit time 4096 phi
    s.writeF(0x00); // no modulation: SDO = the serial data
    s.resetDivider();
    auto ignore = [](uint32_t, bool) {};
    s.advance(2048, ignore); // to a rising clock edge
    CHECK(s.sdo());
    auto bitsOf = [](const std::vector<std::pair<bool, uint64_t>>& runs) {
        std::string out;
        for (const auto& [level, n] : runs)
            for (uint64_t k = 0; k < (n + 2048) / 4096; ++k) out += level ? '1' : '0';
        return out;
    };
    s.writeL(0xA5);
    CHECK(!s.td());
    CHECK(!s.sdo()); // the start bit, at once
    const auto first = sdoRuns(s, 10 * 4096 + 4095, 1);
    CHECK(!s.td()); // the second stop bit is still going
    s.advance(1, ignore);
    CHECK(s.td());
    CHECK(bitsOf(first) == "01010010111"); // 0 10100101 11
    s.writeL(0xF3);
    CHECK(!s.td());
    const auto second = sdoRuns(s, 13 * 4096);
    CHECK(bitsOf(second).compare(0, 13, "0110011111111") == 0); // 0 11001111 11, then mark
    CHECK(s.td());
    CHECK(s.sdo());
}

// F6 = 1: SDO carries FX for a 1 bit and FY for a 0 bit. F = 63H (the
// CE-150's) gives FX = phi/512, FY = phi/1024: 8 and 4 cycles per bit.
TEST(testModulation) {
    LH5811Serial s(kPhi, kPhi);
    s.reset();
    s.writeG(0x17);
    s.writeF(0x63);
    s.resetDivider();
    auto halfPeriods = [&](uint32_t cycles) {
        const auto runs = sdoRuns(s, cycles, 5);
        std::vector<uint64_t> out;
        for (size_t i = 1; i + 1 < runs.size(); ++i) out.push_back(runs[i].second);
        return out;
    };
    for (uint64_t h : halfPeriods(4096)) CHECK(h == 256); // idle mark: FX
    s.writeL(0x00);
    s.advance(4096, [](uint32_t, bool) {}); // to the next clock rise: the start bit
    // The start bit and the data bits (all 0): FY.
    const auto fy = halfPeriods(4 * 4096);
    CHECK(!fy.empty());
    for (uint64_t h : fy) CHECK(h == 512);
}

} // namespace
