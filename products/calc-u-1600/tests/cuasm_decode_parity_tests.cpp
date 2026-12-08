// The debugger's decoders before and after the switch to cuasm's: the old
// decodeLH5801 and decodeZ80 against disasm::decode (libsharpdx's
// cuasm_decode, with the product's resolutions), over every opcode of
// every page with sampled operand bytes at sampled addresses, on length,
// flow and target (the text differs by dialect). They must agree. Where
// cuasm's own answer differs from the CPU core's, the core is the
// reference and disasm::decode resolves it; every such class is reported
// with its count, and a class not listed here fails:
//   lh-vej-f8  LH5801 F8, FA, FC, FE: the core calls through the vector,
//              cuasm knows no instruction (no assembler writes them)
//   z80-dd-op  DD or FD before an opcode without an index form, or before
//              ED: the core runs both as one instruction, cuasm writes the
//              prefix alone
// A length is checked against the core wherever the instruction falls
// through. Runs while the old decoders are still here.

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "../core/CPU/LH5801/LH5801.hpp"
#include "../core/CPU/SC7852/SC7852.hpp"
#include "../core/Debug/Disasm/LH5801Disassembler.hpp"
#include "../core/Debug/Disasm/Z80Disassembler.hpp"
#include "TestHarness.hpp"

namespace {

class ParityLhBus : public LH5801Bus {
public:
    uint8_t mem[65536]{};
    uint8_t me1[65536]{};
    uint8_t readME0(uint16_t a) override { return mem[a]; }
    void writeME0(uint16_t a, uint8_t v) override { mem[a] = v; }
    uint8_t readME1(uint16_t a) override { return me1[a]; }
    void writeME1(uint16_t a, uint8_t v) override { me1[a] = v; }
};

class ParityZBus : public SC7852Bus {
public:
    uint8_t mem[65536]{};
    uint8_t readMem(uint16_t a) override { return mem[a]; }
    void writeMem(uint16_t a, uint8_t v) override { mem[a] = v; }
    bool interruptLevel() const override { return false; }
};

// 64 K of memory: the instruction at `at`, a fixed pattern elsewhere (the
// LH5801's vector table included).
std::vector<uint8_t> memoryWith(uint16_t at, const std::vector<uint8_t>& code) {
    std::vector<uint8_t> m(65536);
    for (std::size_t i = 0; i < m.size(); ++i) m[i] = uint8_t(i * 37 + (i >> 8) * 11 + 5);
    for (std::size_t i = 0; i < code.size(); ++i) m[uint16_t(at + i)] = code[i];
    return m;
}

// How far the core moved the program counter over one instruction at `at`.
int lhAdvance(const std::vector<uint8_t>& mem, uint16_t at) {
    ParityLhBus bus;
    for (std::size_t i = 0; i < mem.size(); ++i) bus.mem[i] = mem[i];
    bus.mem[0xFFFE] = uint8_t(at >> 8);
    bus.mem[0xFFFF] = uint8_t(at);
    LH5801 cpu(bus);
    cpu.reset();
    cpu.setSP(0x7000);
    cpu.step();
    return int(uint16_t(cpu.pc() - at));
}

int zAdvance(const std::vector<uint8_t>& mem, uint16_t at) {
    ParityZBus bus;
    for (std::size_t i = 0; i < mem.size(); ++i) bus.mem[i] = mem[i];
    SC7852 cpu(bus);
    cpu.reset();
    cpu.setPC(at);
    cpu.setSP(0x7000);
    cpu.setBC(0x0001);   // block moves and compares stop after one round
    cpu.step();
    return int(uint16_t(cpu.pc() - at));
}

const char* flowName(disasm::Flow f) {
    switch (f) {
    case disasm::Flow::None: return "none";
    case disasm::Flow::Jump: return "jump";
    case disasm::Flow::CondJump: return "cond-jump";
    case disasm::Flow::Call: return "call";
    case disasm::Flow::CondCall: return "cond-call";
    case disasm::Flow::Vector: return "vector";
    case disasm::Flow::Return: return "return";
    case disasm::Flow::CondReturn: return "cond-return";
    case disasm::Flow::Halt: return "halt";
    }
    return "?";
}

std::string hexBytes(const std::vector<uint8_t>& mem, uint16_t at, int n) {
    std::string s;
    char b[4];
    for (int i = 0; i < n; ++i) {
        std::snprintf(b, sizeof b, "%s%02X", i ? " " : "", mem[uint16_t(at + i)]);
        s += b;
    }
    return s;
}

struct Tally {
    std::size_t compared = 0, agreed = 0;
    // class -> count, first examples
    std::map<std::string, std::pair<std::size_t, std::vector<std::string>>> classes;
    void add(const std::string& cls, const std::string& example) {
        auto& c = classes[cls];
        if (c.first++ < 4) c.second.push_back(example);
    }
    void report(const char* cpu) const {
        std::printf("  %s: %zu decodes, %zu agree on length, flow and target\n", cpu, compared, agreed);
        for (const auto& [cls, c] : classes) {
            std::printf("    %zu resolved as the core runs them, %s, e.g.\n", c.first, cls.c_str());
            for (const std::string& e : c.second) std::printf("        %s\n", e.c_str());
        }
    }
};

const std::vector<std::vector<uint8_t>>& operandSamples() {
    static const std::vector<std::vector<uint8_t>> s = {
        {0x00, 0x00, 0x00, 0x00}, {0x12, 0x34, 0x56, 0x78}, {0xFF, 0xFF, 0xFF, 0xFF},
        {0x80, 0x7F, 0x01, 0xFE}, {0x05, 0xC0, 0x20, 0x9A},
    };
    return s;
}

const uint16_t kAddresses[] = {0x4000, 0x0003, 0xFFF8};

disasm::Flow rawFlow(sharpdx::Flow f) {
    switch (f) {
    case sharpdx::Flow::None: return disasm::Flow::None;
    case sharpdx::Flow::Jump:
    case sharpdx::Flow::Indirect: return disasm::Flow::Jump;
    case sharpdx::Flow::CondJump: return disasm::Flow::CondJump;
    case sharpdx::Flow::Call: return disasm::Flow::Call;
    case sharpdx::Flow::CondCall: return disasm::Flow::CondCall;
    case sharpdx::Flow::Vector: return disasm::Flow::Vector;
    case sharpdx::Flow::Return: return disasm::Flow::Return;
    case sharpdx::Flow::CondReturn: return disasm::Flow::CondReturn;
    case sharpdx::Flow::Halt: return disasm::Flow::Halt;
    }
    return disasm::Flow::None;
}

using Decoder = disasm::Decoded (*)(uint16_t, const disasm::FetchFn&, const disasm::SymbolFn&);

const char* const kClasses[] = {"lh-vej-f8", "z80-dd-op"};

// The class of a difference between cuasm's own answer and the product's.
std::string resolution(sharpdx::Cpu cpu, const std::vector<uint8_t>& code) {
    if (cpu != sharpdx::Cpu::Z80u) return code.size() > 0 && code[0] >= 0xF8 ? "lh-vej-f8" : "lh-other";
    return code[0] == 0xDD || code[0] == 0xFD ? "z80-dd-op" : "z80-other";
}

// One sweep: `pages` the prefixes, each followed by every opcode and an
// operand sample.
template <class Advance>
Tally sweep(sharpdx::Cpu cpu, Decoder old, const std::vector<std::vector<uint8_t>>& pages, Advance advance) {
    Tally t;
    for (const auto& page : pages) {
        for (int op = 0; op < 256; ++op) {
            for (const auto& sample : operandSamples()) {
                for (uint16_t at : kAddresses) {
                    std::vector<uint8_t> code = page;
                    // DD CB d op / FD CB d op: the displacement before the opcode.
                    if (page.size() == 2 && page[1] == 0xCB) code.push_back(sample[0]);
                    code.push_back(uint8_t(op));
                    code.insert(code.end(), sample.begin(), sample.end());
                    const std::vector<uint8_t> mem = memoryWith(at, code);
                    const disasm::FetchFn fetch = [&mem](uint16_t a) { return mem[a]; };
                    const disasm::Decoded a = old(at, fetch, {});
                    const disasm::Decoded b = disasm::decode(cpu, at, fetch);
                    const std::optional<sharpdx::Instruction> raw = sharpdx::decode(cpu, at, fetch);
                    ++t.compared;
                    char e[256];
                    std::snprintf(e, sizeof e, "%04X %s: old \"%s\" %d %s %s%04X, new \"%s\" %d %s %s%04X", at,
                                  hexBytes(mem, at, std::max(a.len, b.len)).c_str(), a.text.c_str(), a.len,
                                  flowName(a.flow), a.hasTarget ? "" : "-", a.target, b.text.c_str(), b.len,
                                  flowName(b.flow), b.hasTarget ? "" : "-", b.target);
                    const bool sameTarget = a.hasTarget == b.hasTarget && (!a.hasTarget || a.target == b.target);
                    if (a.len == b.len && a.flow == b.flow && sameTarget) ++t.agreed;
                    else {
                        std::fprintf(stderr, "  old and new disagree: %s\n", e);
                        testharness::failCount()++;
                    }
                    if (raw && (raw->len != b.len || rawFlow(raw->flow) != b.flow ||
                                raw->target.has_value() != b.hasTarget))
                        t.add(resolution(cpu, code), e);
                    // The core is the reference for every length it can show.
                    // (A DD or FD before another: the core carries the later one
                    // into its next step, which starts the next instruction.)
                    const bool carried = cpu == sharpdx::Cpu::Z80u && (code[0] == 0xDD || code[0] == 0xFD) &&
                                         code.size() > 1 && (code[1] == 0xDD || code[1] == 0xFD);
                    // (The repeating block instructions, ED B0-B3 and B8-BB, run
                    // until their counter is out: 2 bytes either way.)
                    const std::size_t ed = code[0] == 0xED ? 0 : code.size() > 1 && code[1] == 0xED ? 1 : 99;
                    const bool repeats = cpu == sharpdx::Cpu::Z80u && ed + 1 < code.size() && (code[ed + 1] & 0xF4) == 0xB0;
                    if (b.flow == disasm::Flow::None && !carried && !repeats) {
                        const int moved = advance(mem, at);
                        if (moved != b.len) {
                            std::fprintf(stderr, "  core moved %d: %s\n", moved, e);
                            testharness::failCount()++;
                        }
                    }
                }
            }
        }
    }
    for (const auto& [cls, c] : t.classes) {
        bool known = false;
        for (const char* k : kClasses) known = known || cls == k;
        if (!known) {
            std::fprintf(stderr, "  a class of its own (%s): %s\n", cls.c_str(), c.second.front().c_str());
            testharness::failCount()++;
        }
    }
    return t;
}

} // namespace

TEST(cuasm_decode_parity_lh5801) {
    for (sharpdx::Cpu cpu : {sharpdx::Cpu::Lh5801, sharpdx::Cpu::Lh5803}) {
        const Tally t = sweep(cpu, disasm::decodeLH5801, {{}, {0xFD}}, lhAdvance);
        t.report(cpu == sharpdx::Cpu::Lh5801 ? "LH5801" : "LH5803");
        CHECK_EQ(t.agreed, t.compared);
        CHECK(t.compared > 7000);
    }
}

TEST(cuasm_decode_parity_z80) {
    const Tally t = sweep(sharpdx::Cpu::Z80u, disasm::decodeZ80,
                          {{}, {0xCB}, {0xED}, {0xDD}, {0xFD}, {0xDD, 0xCB}, {0xFD, 0xCB}}, zAdvance);
    t.report("Z80");
    CHECK_EQ(t.agreed, t.compared);
    CHECK(t.compared > 25000);
}
