#include "Board/Board1261.hpp"

#include <algorithm>

namespace c1403 {

namespace {
constexpr std::size_t kBasicSize = 0x8000;
constexpr std::uint8_t kStrapIb3 = 0x04, kIb4 = 0x08;
constexpr std::uint8_t kSelLines = kIo1 | kIo2;
} // namespace

Board1261::Board1261(int soundRate)
    : Sc61860Board(kCyclesPerSecond, Sc61860Keyboard::pc1261(), Sc61860Lcd::pc1261(), soundRate),
      ram_(kRamEnd - kRamStart, 0), basic_(kBasicSize, 0xFF) {}

void Board1261::loadRoms(std::span<const std::uint8_t> cpuRom, std::span<const std::uint8_t> basicRom) {
    cpu().loadRom(cpuRom);
    basic_.assign(kBasicSize, 0xFF);
    std::copy_n(basicRom.begin(), std::min(basicRom.size(), kBasicSize), basic_.begin());
}

void Board1261::reset() {
    Sc61860Board::reset();
    drive(Port11Lines{});   // IB, FO and the control port cleared
}

void Board1261::coldStart() {
    std::fill(ram_.begin(), ram_.end(), 0);
    Sc61860Board::coldStart();
    reset();
}

std::optional<std::uint16_t> Board1261::lcdOffset(std::uint16_t a) {
    if ((a & 0xE000) != 0x2000) return std::nullopt;
    const unsigned offset = a & 0xFF;
    if (offset >= Sc61860Lcd::kRamSize) return std::nullopt;
    return static_cast<std::uint16_t>((a & 0x0800 ? Sc61860Lcd::kRamSize : 0) + offset);
}

std::uint8_t Board1261::peek(std::uint16_t a, std::optional<std::uint8_t>) const {
    if (a >= 0x8000) return basic_[a - 0x8000];
    if (ram(a)) return ram_[a - kRamStart];
    if (const auto o = lcdOffset(a)) return lcd().read(*o);
    return kOpenBus;
}

void Board1261::write(std::uint16_t a, std::uint8_t v) {
    if (ram(a)) ram_[a - kRamStart] = v;
    else if (const auto o = lcdOffset(a)) lcd().write(*o, v, clock());
}

// SEL1 and SEL2 are the latch's b4 and b5.
void Board1261::outB(std::uint8_t v) {
    ib_ = v;
    drive(Port11Lines{lines_.busy, lines_.xout,
                      static_cast<std::uint8_t>((lines_.data & ~kSelLines) | ((v >> 4) & kSelLines))});
}

void Board1261::outF(std::uint8_t v) {
    drive(Port11Lines{(v & 0x01) != 0, lines_.xout,
                      static_cast<std::uint8_t>((lines_.data & kSelLines) | ((v & 0x02) ? kDout : 0))});
}

// IB1-IB6 read as latched; IB4 also high where the slide switch or the
// export model's strap joins it with a driven line; IB7 is ACK, IB8 DIN.
std::uint8_t Board1261::inB() {
    syncPort11();
    std::uint8_t v = static_cast<std::uint8_t>(ib_ & 0x3F);
    if (ib_ & (kStrapIb3 | keyboard().slideJoins())) v |= kIb4;
    if (ack_) v |= 0x40;
    if (pins_ & kDin) v |= 0x80;
    return v;
}

} // namespace c1403
