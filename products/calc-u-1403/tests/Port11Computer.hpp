#pragma once
// The computer's side of the 11-pin port for the device tests: lines set
// and ACK polled in the order of the PC-1403 ROM (PC-1403-Ref
// Shared/11-Pin-Port.md: FDD_SELECT 658E, FDD_SENDBYTE 6672, FDD_RECVBYTE
// 6707; DEV_SELECT 4A82 and LPRINT_BYTE 4A13 for the printer), on the
// board's clock.
#include <cstdint>
#include <optional>
#include <vector>

#include "Ce140f/Ce140fWire.hpp"

namespace c1403::test {

using c1403::Ce140fWire;
using c1403::Port11Device;
using c1403::Port11Lines;

constexpr std::uint64_t kMs = 256;   // cycles per millisecond

// The computer: sets lines and polls ACK every 20 cycles.
struct Computer {
    Port11Device& w;
    Port11Lines l;
    std::uint64_t t = 0;

    void apply() { w.update(l, t); }
    void pass(std::uint64_t cycles) {
        t += cycles;
        apply();
    }
    bool waitAck(bool level, std::uint64_t limit) {
        for (std::uint64_t waited = 0; waited <= limit; waited += 20) {
            apply();
            if (w.ack() == level) return true;
            t += 20;
        }
        return false;
    }
    void busy(bool on) {
        l.busy = on;
        apply();
    }
    bool select(std::uint8_t code) {
        l = Port11Lines{};
        pass(18 * kMs);
        l.xout = true;
        apply();
        l.data = c1403::kDout;
        pass(42 * kMs);
        if (!waitAck(true, 36 * kMs)) return false;
        for (int bit = 0; bit < 8; ++bit) {
            l.data = (code >> bit) & 1 ? c1403::kDout : 0;
            pass(6 * kMs);
            if (!waitAck(true, 3000 * kMs)) return false;
            busy(true);
            if (!waitAck(false, 3000 * kMs)) return false;
            t += 7;
            busy(false);
        }
        l.data = 0;
        apply();
        l.xout = false;
        pass(2 * kMs);
        if (!waitAck(true, 5 * kMs)) return false;
        return waitAck(false, 20 * kMs);
    }
    // The printer's select: 0F wants ACK within about 38 ms of XOUT's fall
    // (DEV_SELECT, answer required); 20 none, a pause of 30 ms.
    bool selectPrinter(std::uint8_t code, bool answer) {
        l = Port11Lines{};
        pass(18 * kMs);
        l.xout = true;
        apply();
        l.data = c1403::kDout;
        pass(42 * kMs);
        if (!waitAck(true, 36 * kMs)) return false;
        for (int bit = 0; bit < 8; ++bit) {
            l.data = (code >> bit) & 1 ? c1403::kDout : 0;
            pass(6 * kMs);
            if (!waitAck(true, 3000 * kMs)) return false;
            busy(true);
            if (!waitAck(false, 3000 * kMs)) return false;
            t += 7;
            busy(false);
        }
        l.data = 0;
        l.xout = false;
        apply();
        if (answer) return waitAck(true, 38 * kMs);
        pass(30 * kMs);
        return true;
    }
    // A data byte to the printer (LPRINT_BYTE): per bit, LSB first, DOUT,
    // ACK low (ready: no time-out, `ready` bounds the test), BUSY high, ACK
    // high, BUSY low.
    bool printByte(std::uint8_t b, std::uint64_t ready = 3000 * kMs) {
        for (int bit = 0; bit < 8; ++bit) {
            l.data = (b >> bit) & 1 ? c1403::kDout : 0;
            apply();
            if (!waitAck(false, ready)) return false;
            busy(true);
            if (!waitAck(true, 3000 * kMs)) return false;
            busy(false);
        }
        l.data = 0;
        apply();
        return true;
    }
    bool sendByte(std::uint8_t b) {
        l.data = b & 0x0F;
        apply();
        if (w.ack()) return false;   // ACK must be low already
        busy(true);
        if (!waitAck(true, 10000 * kMs)) return false;
        busy(false);
        l.data = b >> 4;
        if (!waitAck(false, 3000 * kMs)) return false;
        busy(true);
        if (!waitAck(true, 3000 * kMs)) return false;
        l.data = 0;
        busy(false);
        return waitAck(false, 100000 * kMs);
    }
    std::optional<std::uint8_t> recvByte() {
        busy(false);
        std::uint8_t b = 0;
        for (int n = 0; n < 2; ++n) {
            if (!waitAck(true, (n == 0 ? 10000 : 2500) * kMs)) return std::nullopt;
            b = static_cast<std::uint8_t>(b | ((w.data() & 0x0F) << (4 * n)));
            busy(true);
            if (!waitAck(false, 2500 * kMs)) return std::nullopt;
            busy(false);
        }
        return b;
    }
    // A frame: select 41, the bytes, their sum; the status.
    std::optional<std::uint8_t> frame(const std::vector<std::uint8_t>& bytes) {
        if (!select(Ce140fWire::kSelectDisk)) return std::nullopt;
        std::uint8_t sum = 0;
        for (std::uint8_t b : bytes) {
            if (!sendByte(b)) return std::nullopt;
            sum = static_cast<std::uint8_t>(sum + b);
        }
        if (!sendByte(sum)) return std::nullopt;
        return recvByte();
    }
    std::vector<std::uint8_t> recv(std::size_t n) {
        std::vector<std::uint8_t> out;
        for (std::size_t i = 0; i < n; ++i)
            if (auto b = recvByte()) out.push_back(*b);
        return out;
    }
};

} // namespace c1403::test
