#include "Board/Board1360.hpp"

#include <algorithm>

namespace c1403 {

namespace {
constexpr std::uint16_t kLcdFirst = 0x2800, kLcdEnd = 0x3200;
constexpr std::uint16_t kBankR = 0x3400, kBankD = 0x3600, kPortU = 0x3800, kPortL = 0x3A00, kSlot = 0x3C00,
                        kKey = 0x3E00;
} // namespace

Board1360::Board1360(std::size_t slot1Bytes, std::size_t slot2Bytes, int soundRate)
    : Sc61860Board(kCyclesPerSecond, Sc61860Keyboard::pc1360(), Sc61860Lcd::pc1360(), soundRate) {
    cards_[0].assign(slot1Bytes, 0);
    cards_[1].assign(slot2Bytes, 0);
    for (auto& b : banks_) b.assign(kBankSize, 0xFF);
}

void Board1360::loadRoms(std::span<const std::uint8_t> cpuRom,
                         const std::array<std::span<const std::uint8_t>, kBanks>& banks) {
    cpu().loadRom(cpuRom);
    for (std::size_t i = 0; i < kBanks; ++i) {
        banks_[i].assign(kBankSize, 0xFF);
        std::copy_n(banks[i].begin(), std::min(banks[i].size(), kBankSize), banks_[i].begin());
    }
}

// The CPU's reset clears its ports, so FO selects bank C0 again and XOUT
// drops; the gate array's registers keep what they hold.
void Board1360::reset() {
    Sc61860Board::reset();
    c1_ = false;
    drive(Port11Lines{(portU_ & 0x01) != 0, false, static_cast<std::uint8_t>(portL_ & 0x0F)});
}

void Board1360::coldStart() {
    for (auto& c : cards_) std::fill(c.begin(), c.end(), 0);
    Sc61860Board::coldStart();
    bank_ = 0;
    portU_ = portL_ = 0;
    slot_ = kSlotBanked;
    strobe_ = 0;
    reset();
}

std::optional<std::uint16_t> Board1360::lcdOffset(std::uint16_t a) {
    if (a < kLcdFirst || a >= kLcdEnd) return std::nullopt;
    const unsigned driver = (a - kLcdFirst) >> 9;
    const unsigned offset = a & 0xFF;   // the image 256 bytes higher
    if (offset >= Sc61860Lcd::kRamSize) return std::nullopt;
    return static_cast<std::uint16_t>(driver * Sc61860Lcd::kRamSize + offset);
}

const std::uint8_t* Board1360::cell(std::uint16_t a) const {
    if (a < 0x8000) return nullptr;
    const auto in = [&](const std::vector<std::uint8_t>& card, std::uint32_t offset) -> const std::uint8_t* {
        return card.empty() ? nullptr : &card[offset & (card.size() - 1)];
    };
    const bool stacked = (slot_ & 0x0C) == 0x08 || (slot_ & 0x0C) == 0x00;
    if (!stacked) return in(cards_[c1_ ? 1 : 0], a - 0x8000u);
    // Stacked: the top card in a window of the size SLOT names, the other
    // one just below it.
    const std::size_t top = (slot_ & 0x08) ? 1 : 0;
    const std::uint32_t window = 0x800u << (slot_ & 0x03);
    const std::uint32_t topStart = 0x10000u - window;
    if (a >= topStart) return in(cards_[top], a - topStart);
    const std::vector<std::uint8_t>& below = cards_[1 - top];
    if (below.empty() || a < topStart - below.size()) return nullptr;
    return &below[a - (topStart - below.size())];
}

std::uint8_t Board1360::strobeLines() const {
    if (strobe_ == 0x0F) return 0xFF;
    if (strobe_ >= 1 && strobe_ <= 8) return static_cast<std::uint8_t>(1u << (strobe_ - 1));
    return 0;
}

std::uint8_t Board1360::peek(std::uint16_t a, std::optional<std::uint8_t> bank) const {
    if (a >= 0x8000) {
        const std::uint8_t* c = cell(a);
        return c ? *c : kOpenBus;
    }
    if (a >= 0x4000) return banks_[bank.value_or(bank_) & (kBanks - 1)][a - 0x4000];
    if (const auto o = lcdOffset(a)) return lcd().read(*o);
    return kOpenBus;
}

bool Board1360::writable(std::uint16_t a) const {
    if (a >= 0x8000) return cell(a) != nullptr;
    if (lcdOffset(a)) return true;
    return a >= kBankR && a < 0x4000;
}

void Board1360::write(std::uint16_t a, std::uint8_t v) {
    if (a >= 0x8000) {
        if (std::uint8_t* c = cell(a)) *c = v;
        return;
    }
    if (const auto o = lcdOffset(a)) {
        lcd().write(*o, v, clock());
        return;
    }
    const std::uint8_t nibble = static_cast<std::uint8_t>(v & 0x0F);
    switch (a & 0xFE00) {
    case kBankR: bank_ = static_cast<std::uint8_t>(nibble & (kBanks - 1)); break;
    case kBankD: break;   // the PC-1360K's kanji ROM
    case kPortU:
        portU_ = nibble;
        drive(Port11Lines{(nibble & 0x01) != 0, lines_.xout, lines_.data});
        break;
    case kPortL:
        portL_ = nibble;
        drive(Port11Lines{lines_.busy, lines_.xout, nibble});
        break;
    case kSlot: slot_ = nibble; break;
    case kKey: strobe_ = nibble; break;
    default: break;   // ROM and open bus
    }
}

// IB b0-b3 read the data pins (PORT L and a device share each pin), b4 ACK;
// b5-b7, the serial port's RD, CS and CD, read as latched.
std::uint8_t Board1360::inB() {
    syncPort11();
    std::uint8_t v = static_cast<std::uint8_t>(ib_ & 0xE0);
    v = static_cast<std::uint8_t>(v | ((portL_ | pins_) & 0x0F));
    if (ack_) v |= 0x10;
    return v;
}

} // namespace c1403
