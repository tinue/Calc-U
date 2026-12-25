#include "Board/Board.hpp"

#include <algorithm>

// The devices around the CPU: the tape input, the control port, the 11-pin port.

namespace c1403 {

bool Board::xin(std::uint32_t after) {
    for (const Port11Device* d : devices_)
        if (d->xin(after)) return true;
    return false;
}

void Board::control(std::uint8_t v) {
    lcd_.setControl(v, clock());
    buzzer_.setCode(static_cast<std::uint8_t>((v >> 4) & 0x07), clock());
    drive(Port11Lines{lines_.busy, ((v >> 4) & 0x07) == 0x01, lines_.data});
}

void Board::plugPort11(Port11Device* d) {
    if (std::find(devices_.begin(), devices_.end(), d) == devices_.end()) devices_.push_back(d);
    syncPort11();
}

void Board::unplugPort11(Port11Device* d) {
    devices_.erase(std::remove(devices_.begin(), devices_.end(), d), devices_.end());
    syncPort11();
}

void Board::syncPort11() {
    ack_ = false;
    pins_ = 0;
    for (Port11Device* d : devices_) {
        d->update(lines_, clock());
        ack_ = ack_ || d->ack();
        pins_ = static_cast<std::uint8_t>(pins_ | (d->data() & 0x0F));
    }
}

void Board::drive(Port11Lines l) {
    if (l == lines_) return;
    lines_ = l;
    syncPort11();
}

} // namespace c1403
