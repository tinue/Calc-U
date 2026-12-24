#include "Board/Board1350.hpp"

#include <algorithm>

namespace c1403 {

namespace {
constexpr std::size_t kBasicSize = 0x8000;
constexpr std::uint16_t kLcdFirst = 0x7000, kLcdEnd = 0x7A00, kKeyStrobe = 0x7E00;
constexpr std::uint16_t kSystemCells = 0x6F00, kAngleUnit = 0x787C;
constexpr std::size_t kSavedCells = 0x2A, kSavedAt = 0x06;
} // namespace

Board1350::Board1350(int soundRate)
    : Sc61860Board(kCyclesPerSecond, Sc61860Keyboard::pc1350(), Sc61860Lcd::pc1350(), soundRate),
      ram_(kRamEnd - kRamStart, 0), basic_(kBasicSize, 0xFF) {}

void Board1350::loadRoms(std::span<const std::uint8_t> cpuRom, std::span<const std::uint8_t> basicRom) {
    cpu().loadRom(cpuRom);
    basic_ = romImage(basicRom, kBasicSize);
}

bool Board1350::setCard(int slot, std::vector<std::uint8_t> bytes) {
    if (slot != 0 || (bytes.size() != 0x2000 && bytes.size() != 0x4000)) return false;
    card_ = std::move(bytes);
    ++cardRevision_;
    return true;
}

std::vector<std::uint8_t> Board1350::takeCard(int slot) {
    if (slot != 0) return {};
    std::vector<std::uint8_t> out = std::move(card_);
    card_.clear();
    ++cardRevision_;
    return out;
}

const std::vector<std::uint8_t>& Board1350::card(int slot) const {
    static const std::vector<std::uint8_t> kNone;
    return slot == 0 ? card_ : kNone;
}

std::vector<std::uint8_t> Board1350::cardSwitchedOff(int slot) const {
    std::vector<std::uint8_t> out = card(slot);
    if (out.empty() || cpu().off()) return out;
    // Only a card the ROM has set up: 6F00 names its start, b1 2000, b2 4000.
    const std::uint8_t start = peek(kSystemCells);
    if (!(start & (out.size() == 0x4000 ? 0x02 : 0x04))) return out;
    std::copy_n(ram_.begin() + (kSystemCells - kRamStart), kSavedCells, out.begin() + kSavedAt);
    return out;
}

std::uint32_t Board1350::cardsStart() const { return kRamStart - static_cast<std::uint32_t>(card_.size()); }

void Board1350::reset() {
    Sc61860Board::reset();
    drive(Port11Lines{});   // FO and the control port cleared
}

void Board1350::coldStart() {
    std::fill(ram_.begin(), ram_.end(), 0);
    Sc61860Board::coldStart();
    // The angle unit, DEGREE, in the display RAM: the ROM sets it only when it
    // starts from scratch, not when a new machine starts with its card's memory.
    lcd().write(*lcdOffset(kAngleUnit), 0x01, clock());
    strobes_ = 0;
    reset();
}

std::optional<std::uint16_t> Board1350::lcdOffset(std::uint16_t a) {
    if (a < kLcdFirst || a >= kLcdEnd) return std::nullopt;
    const unsigned offset = a & 0xFF;   // the image 256 bytes higher
    if (offset >= Sc61860Lcd::kRamSize) return std::nullopt;
    return static_cast<std::uint16_t>(((a - kLcdFirst) >> 9) * Sc61860Lcd::kRamSize + offset);
}

std::uint8_t Board1350::peek(std::uint16_t a, std::optional<std::uint8_t>) const {
    if (a >= 0x8000) return basic_[a - 0x8000];
    if (a >= kRamStart && a < kRamEnd) return ram_[a - kRamStart];
    if (onCard(a)) return card_[cardOffset(a)];
    if (const auto o = lcdOffset(a)) return lcd().read(*o);
    return kOpenBus;
}

bool Board1350::writable(std::uint16_t a) const {
    return ram(a) || lcdOffset(a) || (a >= kKeyStrobe && a < 0x8000);
}

void Board1350::write(std::uint16_t a, std::uint8_t v) {
    if (a >= 0x8000) return;
    if (a >= kKeyStrobe) {
        strobes_ = v;
    } else if (a >= kRamStart && a < kRamEnd) {
        // What a card taken out now would hold changes with the system cells.
        if (std::uint8_t& cell = ram_[a - kRamStart]; cell != v) {
            cell = v;
            if (a >= kSystemCells && a < kSystemCells + kSavedCells) ++cardRevision_;
        }
    } else if (onCard(a)) {
        if (std::uint8_t& cell = card_[cardOffset(a)]; cell != v) {
            cell = v;
            ++cardRevision_;
        }
    } else if (const auto o = lcdOffset(a)) {
        lcd().write(*o, v, clock());
    }
}

void Board1350::outF(std::uint8_t v) {
    drive(Port11Lines{(v & 0x04) != 0, lines_.xout, static_cast<std::uint8_t>((v & 0x02) ? kDout : 0)});
}

} // namespace c1403
