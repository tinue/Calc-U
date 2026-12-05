#include "Ce126p/Ce126p.hpp"

#include <algorithm>

using calcu::machine::ControlDescriptor;
using calcu::machine::ControlForm;
using calcu::machine::ControlId;

namespace c1403 {

std::vector<ControlDescriptor> Ce126p::controlDescriptors() { return {{kFeed, ControlForm::Key, "FEED"}}; }

Ce126p::Ce126p(std::uint32_t cyclesPerSecond)
    : controls_(controlDescriptors(), [this](const ControlId& id, bool on) {
          if (id == kFeed && on) feed();
      }),
      answerCycles_(cyclesPerSecond / 125), lineCycles_(cyclesPerSecond * 5ull / 4),
      deck_(static_cast<double>(cyclesPerSecond)) {}

void Ce126p::tapeOut(bool level, std::uint64_t cycles) {
    deck_.setOutputLevel(level);
    deck_.advance(cycles);
}

void Ce126p::update(const Port11Lines& lines, std::uint64_t cycle) {
    timed(cycle);   // what was due, with the lines as they were
    now_ = cycle;
    const Port11Lines was = lines_;
    lines_ = lines;
    if (!was.xout && lines.xout) {   // a new select, whatever was under way
        state_ = State::Idle;
        held_ = false;
        ack_ = false;
    }
    if (state_ == State::Idle) {
        if (const auto code = select_.step(was, lines)) {
            if (*code == kSelectTest) {
                ack_ = true;
                answerEnd_ = cycle + answerCycles_;
                state_ = State::Answer;
            } else if (*code == kSelectPrinter) {
                state_ = State::Data;
                bits_ = 0;
                byte_ = 0;
                held_ = false;
            } else if (*code == kSelectRemoteOn) {
                deck_.setMotor(true);
            } else if (*code == kSelectRemoteOff) {
                deck_.setMotor(false);
            }   // else another device's code
        }
    } else if (state_ == State::Data) {
        if (!was.busy && lines.busy && !held_) {
            if (lines.data & kDout) byte_ = static_cast<std::uint8_t>(byte_ | (1u << bits_));
            held_ = true;
        } else if (was.busy && !lines.busy && held_) {
            held_ = false;
            if (++bits_ == 8) {
                const std::uint8_t byte = byte_;
                bits_ = 0;
                byte_ = 0;
                received(byte);
            }
        }
    }
    timed(cycle);
}

void Ce126p::timed(std::uint64_t cycle) {
    if (state_ == State::Answer && cycle >= answerEnd_) {
        ack_ = false;
        state_ = State::Idle;
    }
    if (state_ == State::Data) ack_ = held_ || cycle < busyUntil_;
}

void Ce126p::received(std::uint8_t byte) {
    switch (byte) {
    case 0x0D:
        printLine();
        break;
    case 0x0E:
    case 0x0F:
        break;
    case 0x0A:
        feed();
        [[fallthrough]];
    default:
        if (line_.size() < ce126ppaper::kPositions) line_.push_back(byte);
        break;
    }
}

void Ce126p::printLine() {
    emitTextLine(ce126ppaper::lineText(line_), calcu::paper::Position{0, standing_});
    for (const auto& d : ce126ppaper::lineDots(line_, standing_)) emitDot(d.at, d.darkness);
    feedTo(standing_ + ce126ppaper::kLine);
    line_.clear();
    busyUntil_ = std::max(busyUntil_, now_) + lineCycles_;
}

void Ce126p::feed() {
    emitTextLine(std::string(), calcu::paper::Position{0, standing_});
    feedTo(standing_ + ce126ppaper::kLine);
    busyUntil_ = std::max(busyUntil_, now_) + lineCycles_;
}

void Ce126p::feedTo(calcu::paper::Coord y) {
    emitFedTo(y);   // before standing() moves (PaperOutputBase::keep)
    standing_ = y;
}

} // namespace c1403
