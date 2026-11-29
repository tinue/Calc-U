#pragma once
#include <memory>
#include <optional>
#include <string>

#include "Board1403/Board1403.hpp"
#include "Debug/Sc61860Debugging.hpp"
#include "Machine/Sc61860Machine.hpp"

// The PC-1403H and the PC-1403 behind the machine interface: board B
// with its ROMs. Reset keeps the RAM; a cold boot empties it, after which the
// ROM asks MEMORY ALL CLEAR O.K.? and waits for ENTER.

namespace c1403 {

class Pc1403Machine final : public Sc61860Machine {
public:
    // `ramBytes`: 0x8000 (PC-1403H) or 0x2000 (PC-1403); `traceModel`: the
    // trace header's model; `images`: the CPU ROM, then the banks 08-0B.
    Pc1403Machine(calcu::machine::MachineDescriptor, std::size_t ramBytes, std::uint16_t traceModel,
                  const std::array<const std::vector<std::uint8_t>*, 5>& images);

    void reset() override;
    void powerCycle() override { reset(); }
    void coldBoot() override;
    bool isKeyReady() const override;
    calcu::machine::DisplayOutput readDisplay() override { return board_.lcd().output(); }

    calcu::machine::Debugging* debugging() override { return &debug_; }

    Board1403& board() { return board_; }

private:
    int runOne() override;
    Registers registers() const override;
    void codeAt(std::uint16_t pc, std::uint8_t out[3]) const override;
    bool executes() const override { return !board_.cpu().off() && !board_.cpu().halted(); }
    void wakeIfDue() override { board_.cpu().wake(); }
    Sc61860Debugging* debugger() override { return &debug_; }
    bool boardKey(const std::string& name, bool down) override;

    Board1403 board_;
    Sc61860Debugging debug_{board_};
    calcu::machine::Ticks lastScan_ = 0;
    bool scanned_ = false;
};

} // namespace c1403
