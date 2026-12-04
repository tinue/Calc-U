#include "Board1403/Board1403.hpp"

#include <algorithm>

namespace c1403 {

Board1403::Board1403(std::size_t ramBytes, int soundRate)
    : cpu_(*this, kCyclesPerSecond), buzzer_(kCyclesPerSecond, soundRate), ram_(ramBytes, 0) {
    for (auto& b : banks_) b.assign(kBankSize, 0xFF);
    buzzer_.setTap([this](bool level, std::uint64_t cycles) {
        for (Port11Device* d : devices_) d->tapeOut(level, cycles);
    });
}

bool Board1403::xin(std::uint32_t after) {
    for (const Port11Device* d : devices_)
        if (d->xin(after)) return true;
    return false;
}

void Board1403::loadRoms(std::span<const std::uint8_t> cpuRom, const std::array<std::span<const std::uint8_t>, 4>& banks) {
    cpu_.loadRom(cpuRom);
    for (std::size_t i = 0; i < banks_.size(); ++i) {
        banks_[i].assign(kBankSize, 0xFF);
        std::copy_n(banks[i].begin(), std::min(banks[i].size(), kBankSize), banks_[i].begin());
    }
}

void Board1403::reset() {
    cpu_.reset();
    ia_ = ib_ = 0;
    strobes_ = 0;
    lcd_.setControl(0, clock());
    buzzer_.setCode(0, clock());
    drive(Port11Lines{false, false, static_cast<std::uint8_t>(ext_ & 0x0F)});   // FO and the control port cleared
}

void Board1403::coldStart() {
    std::fill(ram_.begin(), ram_.end(), 0);
    for (std::uint8_t i = 0; i < Lcd1403::kRamSize; ++i) lcd_.write(i, 0, clock());
    for (int a = 0; a < 0x80; ++a) cpu_.setRam(static_cast<std::uint8_t>(a), 0);
    bank_ = 0x08;
    ext_ = 0;
    reset();
}

std::uint8_t Board1403::peek(std::uint16_t a, std::optional<std::uint8_t> bank) const {
    if (a >= 0x8000) return ram_[a & (ram_.size() - 1)];
    if (a >= 0x4000) return banks_[bank.value_or(bank_) & 0x03][a - 0x4000];
    switch (a & 0xFE00) {   // the gate array decodes A9-A15
    case 0x3000: return lcd_.read(static_cast<std::uint8_t>(a & 0xFF));
    case 0x3A00: return static_cast<std::uint8_t>(ext_ & 0x0F);
    case 0x3C00: return static_cast<std::uint8_t>((bank_ & 0x0F) | (ack_ ? 0x80 : 0x00));
    case 0x3E00: return strobes_;
    default: return kOpenBus;
    }
}

bool Board1403::writable(std::uint16_t a) {
    if (a >= 0x8000) return true;
    if (a < 0x2000 || a >= 0x4000) return false;   // the CPU's ROM, a ROM bank
    switch (a & 0xFE00) {
    case 0x3000: case 0x3A00: case 0x3C00: case 0x3E00: return true;
    default: return false;
    }
}

void Board1403::write(std::uint16_t a, std::uint8_t v) {
    if (a >= 0x8000) {
        ram_[a & (ram_.size() - 1)] = v;
        return;
    }
    switch (a & 0xFE00) {
    case 0x3000: lcd_.write(static_cast<std::uint8_t>(a & 0xFF), v, clock()); break;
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

void Board1403::outC(std::uint8_t v) {
    lcd_.setControl(v, clock());
    buzzer_.setCode(static_cast<std::uint8_t>((v >> 4) & 0x07), clock());
    drive(Port11Lines{lines_.busy, ((v >> 4) & 0x07) == 0x01, lines_.data});
}

void Board1403::outF(std::uint8_t v) { drive(Port11Lines{(v & 0x04) != 0, lines_.xout, lines_.data}); }

void Board1403::plugPort11(Port11Device* d) {
    if (std::find(devices_.begin(), devices_.end(), d) == devices_.end()) devices_.push_back(d);
    syncPort11();
}

void Board1403::unplugPort11(Port11Device* d) {
    devices_.erase(std::remove(devices_.begin(), devices_.end(), d), devices_.end());
    syncPort11();
}

void Board1403::syncPort11() {
    ack_ = false;
    pins_ = 0;
    for (Port11Device* d : devices_) {
        d->update(lines_, clock());
        ack_ = ack_ || d->ack();
        pins_ = static_cast<std::uint8_t>(pins_ | (d->data() & 0x0F));
    }
}

void Board1403::drive(Port11Lines l) {
    if (l == lines_) return;
    lines_ = l;
    syncPort11();
}

} // namespace c1403
