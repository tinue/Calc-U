#include "Board/Board1360.hpp"

#include <algorithm>

namespace c1403 {

namespace {
constexpr std::uint16_t kLcdFirst = 0x2800, kLcdEnd = 0x3200;
constexpr std::uint16_t kBankR = 0x3400, kBankD = 0x3600, kPortU = 0x3800, kPortL = 0x3A00, kSlot = 0x3C00,
                        kKey = 0x3E00;
} // namespace

Board1360::Board1360(int soundRate)
    : Sc61860Board(kCyclesPerSecond, Sc61860Keyboard::pc1360(), Sc61860Lcd::pc1360(), soundRate) {
    for (auto& b : banks_) b.assign(kBankSize, 0xFF);
}

bool Board1360::setCard(int slot, std::vector<std::uint8_t> bytes) {
    const std::size_t s = static_cast<std::size_t>(slot);
    const std::size_t n = bytes.size();
    if (s >= cards_.size() || n < 0x800 || n > 0x8000 || (n & (n - 1)) != 0) return false;
    cards_[s] = std::move(bytes);
    ++revisions_[s];
    return true;
}

std::vector<std::uint8_t> Board1360::takeCard(int slot) {
    const std::size_t s = static_cast<std::size_t>(slot);
    if (s >= cards_.size()) return {};
    std::vector<std::uint8_t> out = std::move(cards_[s]);
    cards_[s].clear();
    ++revisions_[s];
    return out;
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

Board1360::Cell Board1360::cellIn(std::uint16_t a, bool c1) const {
    if (a < 0x8000) return {};
    const auto in = [&](std::size_t slot, std::uint32_t offset) -> Cell {
        const std::vector<std::uint8_t>& card = cards_[slot];
        return card.empty() ? Cell{} : Cell{&card[offset & (card.size() - 1)], slot};
    };
    const bool stacked = (slot_ & 0x0C) == 0x08 || (slot_ & 0x0C) == 0x00;
    if (!stacked) return in(c1 ? 1 : 0, a - 0x8000u);
    // Stacked: the top card in a window of the size SLOT names, the other
    // one just below it.
    const std::size_t top = (slot_ & 0x08) ? 1 : 0;
    const std::uint32_t window = 0x800u << (slot_ & 0x03);
    const std::uint32_t topStart = 0x10000u - window;
    if (a >= topStart) return in(top, a - topStart);
    const std::vector<std::uint8_t>& below = cards_[1 - top];
    if (below.empty() || a < topStart - below.size()) return {};
    return Cell{&below[a - (topStart - below.size())], 1 - top};
}

std::uint32_t Board1360::cardsStart() const {
    const bool stacked = (slot_ & 0x0C) == 0x08 || (slot_ & 0x0C) == 0x00;
    if (!stacked) return 0x10000u - static_cast<std::uint32_t>(cards_[c1_ ? 1 : 0].size());
    const std::size_t top = (slot_ & 0x08) ? 1 : 0;
    if (cards_[top].empty()) return 0x10000u;
    const std::uint32_t topStart = 0x10000u - (0x800u << (slot_ & 0x03));
    return topStart - static_cast<std::uint32_t>(cards_[1 - top].size());
}

std::vector<std::uint8_t> Board1360::cardSwitchedOff(int slot) const {
    const std::size_t want = static_cast<std::size_t>(slot);
    if (want >= cards_.size() || cards_[want].empty() || cpu().off()) return want < cards_.size() ? cards_[want] : std::vector<std::uint8_t>{};
    std::array<std::vector<std::uint8_t>, 2> cards = cards_;
    // A byte of the copies at real address `a`, bank C1 or C0 selected.
    const auto at = [&](std::uint16_t a, bool c1) -> std::uint8_t* {
        const Cell c = cellIn(a, c1);
        if (!c.byte) return nullptr;
        return &cards[c.slot][static_cast<std::size_t>(c.byte - cards_[c.slot].data())];
    };
    // The BASIC memory's logical addresses (IYS_CARD,
    // [ROM:pc1360/cpu-1360.rom@131B]): real ones when it starts at 8000 or
    // above; else below 8000 bank C0 at 8000 higher, from 8000 bank C1.
    const std::uint8_t* high = at(0xFFF7, c1_);
    if (!high) return cards[want];
    const bool real = (*high & 0x80) != 0;
    const auto logical = [&](std::uint16_t a) -> std::uint8_t* {
        if (real) return at(a, c1_);
        return a >= 0x8000 ? at(a, true) : at(static_cast<std::uint16_t>(a + 0x8000), false);
    };
    if (std::uint8_t* mark = at(0xFFF4, c1_)) *mark = 0xA5;   // how it was switched off: the POWER switch
    const std::uint16_t base = static_cast<std::uint16_t>(*high << 8);
    const auto copy = [&](std::uint16_t from, std::uint16_t to, int n) {
        for (int i = 0; i < n; ++i) {
            const std::uint8_t* src = at(static_cast<std::uint16_t>(from + i), c1_);
            std::uint8_t* dst = logical(static_cast<std::uint16_t>(base + to + i));
            if (src && dst) *dst = *src;
        }
    };
    copy(0xFFD6, 0x06, 31);   // FFD6-FFF4 to base+06..24
    copy(0xFFF6, 0x26, 10);   // FFF6-FFFF to base+26..2F; FFF5 and base+25 left out
    return cards[want];
}

std::uint8_t Board1360::strobeLines() const {
    if (strobe_ == 0x0F) return 0xFF;
    if (strobe_ >= 1 && strobe_ <= 8) return static_cast<std::uint8_t>(1u << (strobe_ - 1));
    return 0;
}

std::uint8_t Board1360::peek(std::uint16_t a, std::optional<std::uint8_t> bank) const {
    if (a >= 0x8000) {
        const Cell c = cell(a);
        return c.byte ? *c.byte : kOpenBus;
    }
    if (a >= 0x4000) return banks_[bank.value_or(bank_) & (kBanks - 1)][a - 0x4000];
    if (const auto o = lcdOffset(a)) return lcd().read(*o);
    return kOpenBus;
}

bool Board1360::writable(std::uint16_t a) const {
    if (a >= 0x8000) return cell(a).byte != nullptr;
    if (lcdOffset(a)) return true;
    return a >= kBankR && a < 0x4000;
}

void Board1360::write(std::uint16_t a, std::uint8_t v) {
    if (a >= 0x8000) {
        const Cell c = cell(a);
        if (c.byte && *c.byte != v) {
            *const_cast<std::uint8_t*>(c.byte) = v;   // the card's own byte: cell() finds it in cards_
            ++revisions_[c.slot];
        }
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
