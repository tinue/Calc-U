#include "Board/Board1401.hpp"

#include <algorithm>

namespace c1403 {

namespace {
constexpr std::size_t kBasicSize = 0x8000;
} // namespace

Board1401::Board1401(std::uint16_t ramStart, std::uint32_t cyclesPerSecond, const Sc61860Keyboard::Matrix& keys,
                     const Sc61860Lcd::Panel& panel, int soundRate)
    : Sc61860Board(cyclesPerSecond, keys, panel, soundRate), ramStart_(ramStart), ram_(kRamEnd - ramStart, 0),
      basic_(kBasicSize, 0xFF) {}

void Board1401::loadRoms(std::span<const std::uint8_t> cpuRom, std::span<const std::uint8_t> basicRom) {
    cpu().loadRom(cpuRom);
    basic_.assign(kBasicSize, 0xFF);
    std::copy_n(basicRom.begin(), std::min(basicRom.size(), kBasicSize), basic_.begin());
}

void Board1401::coldStart() {
    std::fill(ram_.begin(), ram_.end(), 0);
    Sc61860Board::coldStart();
    reset();
}

std::uint8_t Board1401::peek(std::uint16_t a, std::optional<std::uint8_t>) const {
    if (a >= 0x8000) return basic_[a - 0x8000];
    if (a >= ramStart_ && a < kRamEnd) return ram_[a - ramStart_];
    if ((a & 0xE000) == 0x6000) return lcd().read(static_cast<std::uint8_t>(a & 0xFF));
    return kOpenBus;
}

bool Board1401::writable(std::uint16_t a) const {
    return (a >= ramStart_ && a < kRamEnd) || (a & 0xE000) == 0x6000;
}

void Board1401::write(std::uint16_t a, std::uint8_t v) {
    if (a >= ramStart_ && a < kRamEnd) ram_[a - ramStart_] = v;
    else if ((a & 0xE000) == 0x6000) lcd().write(static_cast<std::uint8_t>(a & 0xFF), v, clock());
}

// IB1-IB6 read as latched, IB1 also high while the POWER switch is at OFF
// (the ROM reads it with every strobe off, cpu-1401.rom 05CA); IB7 is ACK,
// IB8 DIN.
std::uint8_t Board1401::inB() {
    syncPort11();
    std::uint8_t v = static_cast<std::uint8_t>(ib_ & 0x3F);
    if (keyboard().powerSwitchOff()) v |= 0x01;
    if (ack_) v |= 0x40;
    if (pins_ & kDin) v |= 0x80;
    return v;
}

} // namespace c1403
