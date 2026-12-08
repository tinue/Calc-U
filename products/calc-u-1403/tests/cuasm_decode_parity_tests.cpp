// The debugger's SC61860 decoder before and after the switch to cuasm's:
// the old decodeSc61860 (Debug/Sc61860Decoder) and sc61860Flow against
// decodeSc61860Code and sc61860StepFlow (Debug/Sc61860Code, libsharpdx's
// cuasm_decode), over every opcode with sampled operand bytes at sampled
// addresses, on length, flow and target (the old decoder's target is the
// address in its text; the text differs by dialect). They must agree.
// Where cuasm's own answer differs from the CPU core's, the core is the
// reference; every such class is reported with its count, and a class not
// listed here fails:
//   ptc-call  PTC: cuasm says it falls through (it does, to its DTC); the
//             debugger counts it as the call its DTC makes, for step over
//             and out
//   dtc-table DTC right after a PTC: its cells take in the table (a linear
//             decode cannot tell it from code)
// A length is checked against the core wherever the instruction falls
// through. Runs while the old decoder is still here.

#include <cstdint>
#include <cstdio>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "CPU/Sc61860.hpp"
#include "Debug/Sc61860Code.hpp"
#include "Debug/Sc61860Decoder.hpp"
#include "TestHarness.hpp"
#include "sharpdx/SharpDx.hpp"

using calcu::machine::Flow;

namespace {

class ParityBus final : public c1403::Sc61860Bus {
public:
    std::uint8_t mem[65536]{};
    std::uint8_t read(std::uint16_t a) override { return mem[a]; }
    void write(std::uint16_t a, std::uint8_t v) override { mem[a] = v; }
    std::uint8_t inA() override { return 0; }
    std::uint8_t inB() override { return 0; }
    std::uint8_t testInputs() override { return 0; }
    bool keyHeld() override { return false; }
};

std::vector<std::uint8_t> memoryWith(std::uint16_t at, const std::vector<std::uint8_t>& code) {
    std::vector<std::uint8_t> m(65536);
    for (std::size_t i = 0; i < m.size(); ++i) m[i] = std::uint8_t(i * 37 + (i >> 8) * 11 + 5);
    for (std::size_t i = 0; i < code.size(); ++i) m[std::uint16_t(at + i)] = code[i];
    return m;
}

// How far the core moved the program counter over one instruction at `at`.
int advance(const std::vector<std::uint8_t>& mem, std::uint16_t at) {
    ParityBus bus;
    for (std::size_t i = 0; i < mem.size(); ++i) bus.mem[i] = mem[i];
    c1403::Sc61860 cpu{bus, 256'000};
    cpu.reset();
    cpu.setPc(at);
    cpu.setR(0x5C);
    cpu.step();
    return int(std::uint16_t(cpu.pc() - at));
}

// The address the old decoder's text ends with ("JRNZP $E041", "CASE1 $02,$E050").
std::optional<std::uint16_t> oldTarget(const std::string& text) {
    const auto dollar = text.rfind('$');
    if (dollar == std::string::npos || text.size() - dollar != 5 || text.find(';') != std::string::npos) return std::nullopt;
    return std::uint16_t(std::stoul(text.substr(dollar + 1), nullptr, 16));
}

const char* flowName(Flow f) {
    switch (f) {
    case Flow::Other: return "other";
    case Flow::Call: return "call";
    case Flow::Return: return "return";
    case Flow::CondReturn: return "cond-return";
    case Flow::Jump: return "jump";
    }
    return "?";
}

Flow stepFlowOf(sharpdx::Flow f) {
    switch (f) {
    case sharpdx::Flow::Call:
    case sharpdx::Flow::CondCall:
    case sharpdx::Flow::Vector: return Flow::Call;
    case sharpdx::Flow::Return: return Flow::Return;
    case sharpdx::Flow::CondReturn: return Flow::CondReturn;
    case sharpdx::Flow::Jump:
    case sharpdx::Flow::Indirect: return Flow::Jump;
    default: return Flow::Other;
    }
}

} // namespace

TEST(cuasm_decode_parity_sc61860) {
    const std::vector<std::vector<std::uint8_t>> samples = {
        {0x00, 0x00, 0x00}, {0x12, 0x34, 0x56}, {0xFF, 0xFF, 0xFF}, {0x80, 0x7F, 0x01}, {0x05, 0xC0, 0x20},
    };
    const std::uint16_t addresses[] = {0x8000, 0x2003, 0xFFFC};
    std::size_t compared = 0, agreed = 0, cored = 0;
    std::map<std::string, std::pair<std::size_t, std::string>> classes;
    for (unsigned op = 0; op < 256; ++op) {
        for (const auto& sample : samples) {
            for (std::uint16_t at : addresses) {
                std::vector<std::uint8_t> code{std::uint8_t(op)};
                code.insert(code.end(), sample.begin(), sample.end());
                const std::vector<std::uint8_t> mem = memoryWith(at, code);
                const c1403::Sc61860Cell cell = [&mem](std::uint16_t a) -> std::optional<std::uint8_t> { return mem[a]; };
                const c1403::Sc61860Instruction a = c1403::decodeSc61860(at, cell);
                const auto b = c1403::decodeSc61860Code(at, cell);
                const auto raw = sharpdx::decode(sharpdx::Cpu::Sc61860, at, [&mem](std::uint16_t x) { return mem[x]; });
                ++compared;
                if (!b || !raw) {
                    std::fprintf(stderr, "  %04X %02X: no decode\n", at, op);
                    testharness::failCount()++;
                    continue;
                }
                const Flow fa = c1403::sc61860Flow(std::uint8_t(op)), fb = c1403::sc61860StepFlow(std::uint8_t(op));
                const bool targeted = raw->flow == sharpdx::Flow::Jump || raw->flow == sharpdx::Flow::CondJump ||
                                      raw->flow == sharpdx::Flow::Call;
                const std::optional<std::uint16_t> ta = targeted ? oldTarget(a.text) : std::nullopt;
                char e[200];
                std::snprintf(e, sizeof e, "%04X %02X %02X %02X: old \"%s\" %u %s, new \"%s\" %u %s %s%04X", at, op,
                              sample[0], sample[1], a.text.c_str(), a.cells, flowName(fa), b->text.c_str(), b->cells,
                              flowName(fb), raw->target ? "" : "-", raw->target.value_or(0));
                if (a.cells == b->cells && fa == fb && ta == (targeted ? raw->target : std::nullopt)) ++agreed;
                else {
                    std::fprintf(stderr, "  old and new disagree: %s\n", e);
                    testharness::failCount()++;
                }
                if (stepFlowOf(raw->flow) != fb || raw->len != b->cells) {
                    const std::string cls = op == 0x7A ? "ptc-call" : op == 0x69 ? "dtc-table" : "other";
                    auto& c = classes[cls];
                    if (c.first++ == 0) c.second = e;
                }
                // The core is the reference for every length it can show.
                if (raw->flow == sharpdx::Flow::None) {
                    const int moved = advance(mem, at);
                    ++cored;
                    if (moved != int(raw->len)) {
                        std::fprintf(stderr, "  core moved %d: %s\n", moved, e);
                        testharness::failCount()++;
                    }
                }
            }
        }
    }
    std::printf("  SC61860: %zu decodes, %zu agree on length, flow and target, %zu lengths run on the core\n", compared,
                agreed, cored);
    for (const auto& [cls, c] : classes) {
        std::printf("    %zu resolved in the debugger, %s, e.g. %s\n", c.first, cls.c_str(), c.second.c_str());
        if (cls != "ptc-call" && cls != "dtc-table") {
            std::fprintf(stderr, "  a class of its own (%s): %s\n", cls.c_str(), c.second.c_str());
            testharness::failCount()++;
        }
    }
    CHECK_EQ(agreed, compared);
    CHECK(cored > 2000);
}
