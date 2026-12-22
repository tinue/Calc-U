#include "Board/Sc61860Board.hpp"

#include <algorithm>

namespace c1403 {

Sc61860Board::Sc61860Board(std::uint32_t cyclesPerSecond, const Sc61860Keyboard::Matrix& keys,
                           const Sc61860Lcd::Panel& panel, int soundRate)
    : cyclesPerSecond_(cyclesPerSecond), cpu_(*this, cyclesPerSecond), lcd_(panel), keyboard_(keys),
      buzzer_(soundRate, cyclesPerSecond) {
    buzzer_.setTap([this](bool level, std::uint64_t cycles) {
        for (Port11Device* d : devices_) d->tapeOut(level, cycles);
    });
}

bool Sc61860Board::xin(std::uint32_t after) {
    for (const Port11Device* d : devices_)
        if (d->xin(after)) return true;
    return false;
}

void Sc61860Board::reset() {
    cpu_.reset();
    ia_ = ib_ = 0;
    lcd_.setControl(0, clock());
    buzzer_.setCode(0, clock());
}

void Sc61860Board::coldStart() {
    for (std::size_t i = 0; i < lcd_.panel().ramSize(); ++i) lcd_.write(static_cast<std::uint16_t>(i), 0, clock());
    for (int a = 0; a < 0x80; ++a) cpu_.setRam(static_cast<std::uint8_t>(a), 0);
}

void Sc61860Board::control(std::uint8_t v) {
    lcd_.setControl(v, clock());
    buzzer_.setCode(static_cast<std::uint8_t>((v >> 4) & 0x07), clock());
    drive(Port11Lines{lines_.busy, ((v >> 4) & 0x07) == 0x01, lines_.data});
}

void Sc61860Board::plugPort11(Port11Device* d) {
    if (std::find(devices_.begin(), devices_.end(), d) == devices_.end()) devices_.push_back(d);
    syncPort11();
}

void Sc61860Board::unplugPort11(Port11Device* d) {
    devices_.erase(std::remove(devices_.begin(), devices_.end(), d), devices_.end());
    syncPort11();
}

void Sc61860Board::syncPort11() {
    ack_ = false;
    pins_ = 0;
    for (Port11Device* d : devices_) {
        d->update(lines_, clock());
        ack_ = ack_ || d->ack();
        pins_ = static_cast<std::uint8_t>(pins_ | (d->data() & 0x0F));
    }
}

void Sc61860Board::drive(Port11Lines l) {
    if (l == lines_) return;
    lines_ = l;
    syncPort11();
}

std::uint8_t Sc61860Board::portIb() {
    syncPort11();
    return static_cast<std::uint8_t>((ib_ & 0x3F) | (ack_ ? 0x40 : 0x00) | ((pins_ & kDin) ? 0x80 : 0x00));
}

std::vector<std::uint8_t> Sc61860Board::romImage(std::span<const std::uint8_t> image, std::size_t size) {
    std::vector<std::uint8_t> out(size, 0xFF);
    std::copy_n(image.begin(), std::min(image.size(), size), out.begin());
    return out;
}

} // namespace c1403
