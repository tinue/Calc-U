#include "Debug/Sc61860Decoder.hpp"

#include <cstdio>

#include "CPU/Sc61860.hpp"

namespace c1403 {

namespace {

std::string hex2(unsigned v) {
    char b[8];
    std::snprintf(b, sizeof b, "$%02X", v & 0xFF);
    return b;
}

std::string hex4(unsigned v) {
    char b[8];
    std::snprintf(b, sizeof b, "$%04X", v & 0xFFFF);
    return b;
}

} // namespace

calcu::machine::Flow sc61860Flow(std::uint8_t op) {
    if (op == 0x78 || op == 0x7A || op >= 0xE0) return calcu::machine::Flow::Call;
    if (op == 0x37) return calcu::machine::Flow::Return;
    // JP, JRP, JRM and CASE2 (to its table's address or its default) always jump.
    if (op == 0x79 || op == 0x2C || op == 0x2D || op == 0x69) return calcu::machine::Flow::Jump;
    return calcu::machine::Flow::Other;
}

Sc61860Instruction decodeSc61860(std::uint16_t address, const Sc61860Fetch& fetch, const Sc61860Names& names) {
    // A cell the decoder may not see reads 0: the operand is shown, if wrong.
    auto cell = [&](unsigned offset) -> std::uint8_t {
        return fetch(static_cast<std::uint16_t>(address + offset)).value_or(0);
    };
    auto addressText = [&](unsigned a) {
        a &= 0xFFFF;
        if (names) {
            std::string n = names(a);
            if (!n.empty()) return n;
        }
        return hex4(a);
    };
    const std::uint8_t op = cell(0);
    const OpcodeInfo& info = opcodeInfo(op);
    Sc61860Instruction out;
    out.flow = sc61860Flow(op);
    out.cells = info.bytes;

    std::string operand;
    switch (info.operand) {
    case OpcodeOperand::None: break;
    case OpcodeOperand::Byte: operand = hex2(cell(1)); break;
    case OpcodeOperand::Word: operand = addressText(static_cast<unsigned>(cell(1) << 8 | cell(2))); break;
    case OpcodeOperand::Lp: operand = hex2(op & 0x3F); break;
    case OpcodeOperand::Cal: operand = addressText(static_cast<unsigned>((op & 0x1F) << 8 | cell(1))); break;
    case OpcodeOperand::Forward: operand = addressText(address + 1u + cell(1)); break;
    case OpcodeOperand::Backward: operand = addressText(address + 1u - cell(1)); break;
    case OpcodeOperand::Case1:
        operand = hex2(cell(1)) + "," + addressText(static_cast<unsigned>(cell(2) << 8 | cell(3)));
        break;
    case OpcodeOperand::Case2: {
        // The count is CASE1's: d entries of 3 cells, then the default.
        out.cells = 1;
        const auto before = [&](unsigned back) { return fetch(static_cast<std::uint16_t>(address - back)); };
        if (const auto case1 = before(4); case1 && *case1 == 0x7A)
            if (const auto d = before(3)) out.cells = 1 + 3u * *d + 2;
        break;
    }
    }

    auto withOperand = [&](std::string m) { return operand.empty() ? m : m + " " + operand; };
    if (info.sc61) {
        out.text = withOperand(info.sc61);
        return out;
    }
    out.text = "DB ";
    for (unsigned i = 0; i < out.cells; ++i) out.text += (i ? "," : "") + hex2(cell(i));
    std::string mnemonic = info.mnemonic;
    if (!mnemonic.empty() && mnemonic.back() == '?') mnemonic.pop_back();
    if (mnemonic != "?" && !mnemonic.empty()) out.text += " ; " + withOperand(mnemonic);
    return out;
}

} // namespace c1403
