#include "Ce140f/Ce140fWire.hpp"

namespace c1403 {

void Ce140fWire::send(const std::vector<std::uint8_t>& bytes) {
    if (bytes.empty()) return;
    queue_.insert(queue_.end(), bytes.begin(), bytes.end());
    if (state_ == State::Receive && nibble_ == 0 && !held_) startSend(now_ + kLeadInCycles);
}

void Ce140fWire::idle() {
    state_ = State::Idle;
    queue_.clear();
    ack_ = false;
    data_ = 0;
    nibble_ = 0;
    held_ = false;
    presented_ = false;
}

void Ce140fWire::startSend(std::uint64_t at) {
    state_ = State::Send;
    sendAt_ = at;
    presented_ = false;
    nibble_ = 0;
    held_ = false;
}

void Ce140fWire::update(const Port11Lines& lines, std::uint64_t cycle) {
    timed(cycle);   // what was due, with the lines as they were
    now_ = cycle;
    const Port11Lines was = lines_;
    lines_ = lines;
    if (!was.xout && lines.xout) idle();   // a new select, whatever was under way
    edges(was, lines, cycle);
    if (state_ == State::Idle && lines.xout && (lines.data & kDout)) {
        state_ = State::SelectBit;
        ack_ = true;
        bits_ = 0;
        code_ = 0;
    }
    timed(cycle);   // a byte that follows at once
}

void Ce140fWire::timed(std::uint64_t cycle) {
    if (state_ == State::SelectAnswer && cycle >= answerEnd_) {
        ack_ = false;
        state_ = code_ == kSelectDisk ? State::Receive : State::Idle;
        nibble_ = 0;
        held_ = false;
        link_.selected(code_);
    }
    if (state_ == State::Send && !presented_ && cycle >= sendAt_ && !queue_.empty()) {
        data_ = static_cast<std::uint8_t>(queue_.front() & 0x0F);
        ack_ = true;
        presented_ = true;
        nibble_ = 0;
        held_ = false;
    }
}

void Ce140fWire::edges(const Port11Lines& was, const Port11Lines& now, std::uint64_t cycle) {
    const bool busyRise = !was.busy && now.busy;
    const bool busyFall = was.busy && !now.busy;
    const bool xoutFall = was.xout && !now.xout;
    switch (state_) {
    case State::Idle:
    case State::SelectAnswer:
        break;
    case State::SelectBit:
        if (xoutFall) {
            idle();
        } else if (busyRise) {
            if (now.data & kDout) code_ = static_cast<std::uint8_t>(code_ | (1u << bits_));
            ++bits_;
            ack_ = false;
            state_ = State::SelectBitTaken;
        }
        break;
    case State::SelectBitTaken:
        if (xoutFall) {
            idle();
        } else if (busyFall) {
            if (bits_ < 8) {
                ack_ = true;
                state_ = State::SelectBit;
            } else {
                state_ = State::SelectEnd;
            }
        }
        break;
    case State::SelectEnd:
        if (xoutFall) {
            if (code_ == kSelectDisk || code_ == kSelectAlone) {
                ack_ = true;
                answerEnd_ = cycle + kAnswerCycles;
                state_ = State::SelectAnswer;
            } else {
                idle();   // another device's code
            }
        }
        break;
    case State::Receive:
        if (busyRise && !held_) {
            if (nibble_ == 0) low_ = static_cast<std::uint8_t>(now.data & 0x0F);
            else low_ = static_cast<std::uint8_t>(low_ | ((now.data & 0x0F) << 4));
            ack_ = true;
            held_ = true;
        } else if (busyFall && held_) {
            ack_ = false;
            held_ = false;
            if (nibble_ == 0) {
                nibble_ = 1;
            } else {
                nibble_ = 0;
                link_.received(low_);   // may queue the answer: send()
            }
        }
        break;
    case State::Send:
        if (!presented_) break;
        if (busyRise && !held_) {
            ack_ = false;
            held_ = true;
        } else if (busyFall && held_) {
            held_ = false;
            if (nibble_ == 0) {
                nibble_ = 1;
                data_ = static_cast<std::uint8_t>(queue_.front() >> 4);
                ack_ = true;
            } else {
                data_ = 0;
                queue_.pop_front();
                presented_ = false;
                nibble_ = 0;
                if (queue_.empty()) state_ = State::Receive;
                else sendAt_ = cycle;   // the next byte at once: the computer waits for ACK high
            }
        }
        break;
    }
}

} // namespace c1403
