#include "Debug/Sc61860Code.hpp"

#include <array>

#include "sharpdx/SharpDx.hpp"

namespace c1403 {

namespace {

constexpr std::uint8_t kPtc = 0x7A, kDtc = 0x69;

struct Opcode {
    calcu::machine::Flow flow = calcu::machine::Flow::Other;
    std::uint8_t cells = 1;
};

// The SC61860's flow and length depend on the opcode alone: cuasm's
// answers, once per opcode.
const std::array<Opcode, 256>& opcodes() {
    static const std::array<Opcode, 256> table = [] {
        std::array<Opcode, 256> t{};
        for (unsigned op = 0; op < 256; ++op) {
            const auto i = sharpdx::decode(sharpdx::Cpu::Sc61860, 0x4000,
                                           [op](std::uint16_t a) { return a == 0x4000 ? std::uint8_t(op) : std::uint8_t(0); });
            if (!i) continue;
            t[op].cells = i->len;
            switch (i->flow) {
            case sharpdx::Flow::Call:
            case sharpdx::Flow::CondCall:
            case sharpdx::Flow::Vector: t[op].flow = calcu::machine::Flow::Call; break;
            case sharpdx::Flow::Return: t[op].flow = calcu::machine::Flow::Return; break;
            case sharpdx::Flow::CondReturn: t[op].flow = calcu::machine::Flow::CondReturn; break;
            case sharpdx::Flow::Jump:
            case sharpdx::Flow::Indirect: t[op].flow = calcu::machine::Flow::Jump; break;
            default: break;
            }
        }
        // PTC pushes the return address of the call its DTC makes: it counts
        // as the call, so that a step over it ends after the table's handler.
        t[kPtc].flow = calcu::machine::Flow::Call;
        return t;
    }();
    return table;
}

} // namespace

calcu::machine::Flow sc61860StepFlow(std::uint8_t opcode) { return opcodes()[opcode].flow; }

std::uint8_t sc61860Cells(std::uint8_t opcode) { return opcodes()[opcode].cells; }

std::optional<calcu::machine::Decoded> decodeSc61860Code(std::uint16_t address, const Sc61860Cell& cell,
                                                         const Sc61860Name& name) {
    const auto fetch = [&cell](std::uint16_t a) { return cell(a).value_or(0); };
    sharpdx::AddressName names;
    if (name) names = [&name](std::uint16_t a) { return name(a); };
    const std::optional<sharpdx::Instruction> i = sharpdx::decode(sharpdx::Cpu::Sc61860, address, fetch, names);
    if (!i) return std::nullopt;
    calcu::machine::Decoded d{i->text, i->len};
    if (fetch(address) == kDtc) {   // the count is the ptc's: d entries of 3 cells, then the default
        const auto before = [&](unsigned back) { return cell(static_cast<std::uint16_t>(address - back)); };
        if (const auto ptc = before(4); ptc && *ptc == kPtc)
            if (const auto count = before(3)) d.cells = 1 + 3u * *count + 2;
    }
    return d;
}

} // namespace c1403
