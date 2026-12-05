#pragma once
#include <cstdint>
#include <optional>

#include "Board1403/Port11.hpp"

// The device select of the 11-pin port as every device sees it
// (PC-1403-Ref Shared/11-Pin-Port.md, protocol 2): XOUT high raises ACK, and
// for a device that tells a select from a tone by DOUT (the CE-140F) XOUT
// and DOUT high; the PC-1401's ROM raises XOUT alone, the PC-1403's both.
// Per bit ACK high, DOUT taken at BUSY high, ACK low, ACK high again at
// BUSY low (not after the eighth bit). When XOUT drops after the eighth bit
// the code is complete; what a device answers then is its own. A rise of
// XOUT always starts a new select. Every device on the port runs one: they
// raise and drop ACK together, the port's ACK is the wired-OR.

namespace c1403 {

class Port11Select {
public:
    explicit Port11Select(bool needsDout = true) : needsDout_(needsDout) {}

    // A change of the computer's lines, `was` to `now`: the code, once XOUT
    // drops after its eight bits.
    std::optional<std::uint8_t> step(const Port11Lines& was, const Port11Lines& now) {
        if (!was.xout && now.xout) reset();
        const bool busyRise = !was.busy && now.busy;
        const bool busyFall = was.busy && !now.busy;
        const bool xoutFall = was.xout && !now.xout;
        std::optional<std::uint8_t> code;
        switch (state_) {
        case State::Idle:
            break;
        case State::Bit:
            if (xoutFall) {
                reset();
            } else if (busyRise) {
                if (now.data & kDout) code_ = static_cast<std::uint8_t>(code_ | (1u << bits_));
                ++bits_;
                ack_ = false;
                state_ = State::BitTaken;
            }
            break;
        case State::BitTaken:
            if (xoutFall) {
                reset();
            } else if (busyFall) {
                if (bits_ < 8) {
                    ack_ = true;
                    state_ = State::Bit;
                } else {
                    state_ = State::End;
                }
            }
            break;
        case State::End:
            if (xoutFall) {
                code = code_;
                reset();
            }
            break;
        }
        if (state_ == State::Idle && !code && now.xout && (!needsDout_ || (now.data & kDout))) {
            state_ = State::Bit;
            ack_ = true;
            bits_ = 0;
            code_ = 0;
        }
        return code;
    }

    void reset() {
        state_ = State::Idle;
        ack_ = false;
    }
    // In a select (from its start to XOUT's fall).
    bool active() const { return state_ != State::Idle; }
    bool ack() const { return ack_; }

private:
    enum class State {
        Idle,      // waiting for XOUT (and DOUT)
        Bit,       // ACK high: waiting for BUSY high with the bit on DOUT
        BitTaken,  // ACK low: waiting for BUSY low
        End,       // eight bits: waiting for XOUT low
    };
    bool needsDout_;
    State state_ = State::Idle;
    bool ack_ = false;
    int bits_ = 0;
    std::uint8_t code_ = 0;
};

} // namespace c1403
