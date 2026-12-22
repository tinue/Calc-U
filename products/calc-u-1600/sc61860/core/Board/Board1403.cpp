#include "Board/Board1403.hpp"

#include <algorithm>

namespace c1403 {

Board1403::Board1403(std::size_t ramBytes, int soundRate, std::uint8_t firstBank)
    : Sc61860Board(kCyclesPerSecond, Sc61860Keyboard::pc1403(), Sc61860Lcd::pc1403(), soundRate), ram_(ramBytes, 0),
      cardSlot_(ramBytes == 0), firstBank_(firstBank) {
    for (auto& b : banks_) b.assign(kBankSize, 0xFF);
}

bool Board1403::setCard(int slot, std::vector<std::uint8_t> bytes) {
    if (!cardSlot_ || slot != 0 || !fits(bytes.size())) return false;
    ram_ = std::move(bytes);
    ++cardRevision_;
    return true;
}

std::vector<std::uint8_t> Board1403::takeCard(int slot) {
    if (!cardSlot_ || slot != 0) return {};
    std::vector<std::uint8_t> out = std::move(ram_);
    ram_.clear();
    ++cardRevision_;
    return out;
}

const std::vector<std::uint8_t>& Board1403::card(int slot) const {
    static const std::vector<std::uint8_t> kNone;
    return cardSlot_ && slot == 0 ? ram_ : kNone;
}

std::vector<std::uint8_t> Board1403::cardSwitchedOff(int slot) const {
    std::vector<std::uint8_t> out = card(slot);
    if (out.empty() || cpu().off()) return out;
    const auto system = out.end() - 0x100;   // FF00
    system[0x1E] = 0xA5;                     // how it was switched off: the POWER switch
    std::copy_n(system, 0x20, out.begin() + 0x06);
    return out;
}

void Board1403::loadRoms(std::span<const std::uint8_t> cpuRom, const std::array<std::span<const std::uint8_t>, 4>& banks) {
    cpu().loadRom(cpuRom);
    for (std::size_t i = 0; i < banks_.size(); ++i) {
        banks_[i].assign(kBankSize, 0xFF);
        std::copy_n(banks[i].begin(), std::min(banks[i].size(), kBankSize), banks_[i].begin());
    }
}

void Board1403::reset() {
    Sc61860Board::reset();
    strobes_ = 0;
    drive(Port11Lines{false, false, static_cast<std::uint8_t>(ext_ & 0x0F)});   // FO and the control port cleared
}

void Board1403::coldStart() {
    if (!cardSlot_) std::fill(ram_.begin(), ram_.end(), 0);
    Sc61860Board::coldStart();
    bank_ = firstBank_;
    ext_ = 0;
    reset();
}

std::uint8_t Board1403::peek(std::uint16_t a, std::optional<std::uint8_t> bank) const {
    if (a >= 0x8000) return ram_.empty() ? kOpenBus : ram_[a & (ram_.size() - 1)];
    if (a >= 0x4000) return banks_[bank.value_or(bank_) & 0x03][a - 0x4000];
    switch (a & 0xFE00) {   // the gate array decodes A9-A15
    case 0x3000: return lcd().read(static_cast<std::uint8_t>(a & 0xFF));
    case 0x3A00: return static_cast<std::uint8_t>(ext_ & 0x0F);
    case 0x3C00: return static_cast<std::uint8_t>((bank_ & 0x0F) | (ack_ ? 0x80 : 0x00));
    case 0x3E00: return strobes_;
    default: return kOpenBus;
    }
}

bool Board1403::writable(std::uint16_t a) const {
    if (a >= 0x8000) return !ram_.empty();
    if (a < 0x2000 || a >= 0x4000) return false;   // the CPU's ROM, a ROM bank
    switch (a & 0xFE00) {
    case 0x3000: case 0x3A00: case 0x3C00: case 0x3E00: return true;
    default: return false;
    }
}

void Board1403::write(std::uint16_t a, std::uint8_t v) {
    if (a >= 0x8000) {
        if (ram_.empty()) return;
        std::uint8_t& cell = ram_[a & (ram_.size() - 1)];
        if (cell != v) ++cardRevision_;
        cell = v;
        return;
    }
    switch (a & 0xFE00) {
    case 0x3000: lcd().write(static_cast<std::uint8_t>(a & 0xFF), v, clock()); break;
    case 0x3A00:
        ext_ = v;
        drive(Port11Lines{lines_.busy, lines_.xout, static_cast<std::uint8_t>(v & 0x0F)});
        break;
    case 0x3C00: bank_ = static_cast<std::uint8_t>(v & 0x0F); break;
    case 0x3E00: strobes_ = v; break;
    default: break;   // ROM and open bus
    }
}

std::uint8_t Board1403::read(std::uint16_t a) {
    if ((a & 0xFE00) == 0x3C00) syncPort11();   // ACK as the device has it now
    return peek(a);
}

// IB b4-b7 read the data pins (the EXT latch and a device share each pin);
// the low nibble is the latch.
std::uint8_t Board1403::inB() {
    syncPort11();
    const std::uint8_t pins = static_cast<std::uint8_t>((ext_ | pins_) & 0x0F);
    return static_cast<std::uint8_t>(ib_ | (pins << 4));
}

} // namespace c1403
