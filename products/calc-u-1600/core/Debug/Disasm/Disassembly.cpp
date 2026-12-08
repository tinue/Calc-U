#include "Disassembly.hpp"

#include <cstdio>

namespace disasm {

std::string hex8(uint8_t v) {
    char buf[8];
    std::snprintf(buf, sizeof buf, "0x%02X", v);
    return buf;
}

std::string hex16(uint16_t v) {
    char buf[8];
    std::snprintf(buf, sizeof buf, "0x%04X", v);
    return buf;
}

namespace {

bool isLh(sharpdx::Cpu cpu) { return cpu == sharpdx::Cpu::Lh5801 || cpu == sharpdx::Cpu::Lh5803; }

// cuasm's instruction, as long and with the flow the CPU cores run it.
std::optional<sharpdx::Instruction> instructionAt(sharpdx::Cpu cpu, uint16_t addr, const FetchFn& fetch,
                                                  const SymbolFn& symbols) {
    std::optional<sharpdx::Instruction> i = sharpdx::decode(cpu, addr, fetch, symbols);
    if (!i || !i->data) return i;
    const uint8_t op = fetch(addr);
    // The LH5801 core calls through the vector table for every even opcode
    // from C0 on: F8, FA, FC and FE too, which no assembler writes as vej.
    if (isLh(cpu) && i->len == 1 && op >= 0xF8 && (op & 1) == 0) {
        i->flow = sharpdx::Flow::Vector;
        i->target = uint16_t(0xFF00 | op);
        return i;
    }
    // The SC7852 core runs a DD or FD before an opcode without an index
    // form (ED too) as one instruction with it: written as the bytes of
    // both, what it does as the comment. Before another DD or FD it is an
    // instruction of its own, as cuasm says.
    const uint8_t next = fetch(uint16_t(addr + 1));
    if (!isLh(cpu) && i->len == 1 && (op == 0xDD || op == 0xFD) && next != 0xDD && next != 0xFD) {
        const std::optional<sharpdx::Instruction> rest = sharpdx::decode(cpu, uint16_t(addr + 1), fetch, symbols);
        if (!rest) return i;
        sharpdx::Instruction both = *rest;
        both.len = uint8_t(rest->len + 1);
        both.undoc = true;
        both.data = true;
        both.text = ".db " + hex8(op);
        for (uint8_t k = 0; k < rest->len; ++k) both.text += ", " + hex8(fetch(uint16_t(addr + 1 + k)));
        const std::size_t comment = rest->text.find(" ; ");
        both.text += " ; " + (rest->data && comment != std::string::npos ? rest->text.substr(comment + 3) : rest->text);
        return both;
    }
    return i;
}

} // namespace

Decoded decode(sharpdx::Cpu cpu, uint16_t addr, const FetchFn& fetch, const SymbolFn& symbols) {
    Decoded d;
    const std::optional<sharpdx::Instruction> i = instructionAt(cpu, addr, fetch, symbols);
    if (!i) {
        d.text = ".db " + hex8(fetch(addr));
        d.illegal = true;
        return d;
    }
    d.text = i->text;
    d.len = i->len;
    d.hasTarget = i->target.has_value();
    d.target = i->target.value_or(0);
    d.undocumented = i->undoc;
    d.illegal = i->data && !i->undoc;   // cuasm knows no instruction there
    switch (i->flow) {
    case sharpdx::Flow::None: d.flow = Flow::None; break;
    case sharpdx::Flow::Jump: d.flow = Flow::Jump; break;
    case sharpdx::Flow::Indirect: d.flow = Flow::Jump; break;   // no target
    case sharpdx::Flow::CondJump: d.flow = Flow::CondJump; break;
    case sharpdx::Flow::Call: d.flow = Flow::Call; break;
    case sharpdx::Flow::CondCall: d.flow = Flow::CondCall; break;
    case sharpdx::Flow::Vector: d.flow = Flow::Vector; break;
    case sharpdx::Flow::Return: d.flow = Flow::Return; break;
    case sharpdx::Flow::CondReturn: d.flow = Flow::CondReturn; break;
    case sharpdx::Flow::Halt: d.flow = Flow::Halt; break;
    }
    // A vector call's target is its handler, read where the vector points.
    if (isLh(cpu) && d.hasTarget && (d.flow == Flow::Vector || d.flow == Flow::CondCall))
        d.target = uint16_t(fetch(d.target) << 8 | fetch(uint16_t(d.target + 1)));
    return d;
}

std::string addrText(uint16_t addr, const SymbolFn& symbols) {
    if (symbols) {
        std::string name = symbols(addr);
        if (!name.empty()) return name;
    }
    return hex16(addr);
}

} // namespace disasm
