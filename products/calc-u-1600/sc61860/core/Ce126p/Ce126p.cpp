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
      lineCycles_(cyclesPerSecond * 5ull / 4),
      deck_(static_cast<double>(cyclesPerSecond)), wire_(*this, cyclesPerSecond), sel_(*this, cyclesPerSecond) {}

void Ce126p::tapeOut(bool level, std::uint64_t cycles) {
    sel_.passed(cycles);   // SEL1 starts the motor with no line changing after it
    deck_.setOutputLevel(level);
    deck_.advance(cycles);
}

void Ce126p::printed(std::uint8_t byte) {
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
    busyForLine();
}

void Ce126p::feed() {
    emitTextLine(std::string(), calcu::paper::Position{0, standing_});
    feedTo(standing_ + ce126ppaper::kLine);
    busyForLine();
}

void Ce126p::busyForLine() {
    busyUntil_ = std::max(busyUntil_, sel_.now()) + lineCycles_;
    wire_.busyUntil(busyUntil_);
    sel_.busyUntil(busyUntil_);
}

void Ce126p::feedTo(calcu::paper::Coord y) {
    emitFedTo(y);   // before standing() moves (PaperOutputBase::keep)
    standing_ = y;
}

} // namespace c1403
