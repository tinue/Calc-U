#include "Program/ProgramLoader.hpp"

#include <array>
#include <cstdio>

namespace c1403::program {

namespace {

std::uint16_t peek16(const ProgramMemory& m, std::uint16_t a) {
    return static_cast<std::uint16_t>(m.peek(a) | (m.peek(static_cast<std::uint16_t>(a + 1)) << 8));
}

std::string hex(std::uint32_t a) {
    char b[8];
    std::snprintf(b, sizeof b, "&%04X", static_cast<unsigned>(a));
    return b;
}

Loaded refused(std::string why) {
    Loaded l;
    l.refusal = std::move(why);
    return l;
}

bool inRam(const ProgramMemory& m, std::uint32_t first, std::size_t size) {
    return first >= m.ramStart() && first + size <= 0x10000;
}

}  // namespace

Loaded loadBasic(ProgramMemory& m, const std::vector<std::uint8_t>& lines, const std::optional<std::string>& password) {
    const std::uint16_t start = peek16(m, kBasicStart);
    const std::uint16_t variables = peek16(m, kVariables);
    const std::uint32_t end = static_cast<std::uint32_t>(start) + 1 + lines.size();
    if (!inRam(m, start, 1) || start >= variables)
        return refused("The BASIC start pointer (" + hex(start) + ") does not point into the BASIC area.");
    if (end >= variables) {
        const std::size_t room = variables - start - 2;   // between the two markers
        return refused("The program needs " + std::to_string(lines.size()) + " bytes; the BASIC area has room for " +
                       std::to_string(room) + ".");
    }
    if (password && password->size() > 7) return refused("The password has more than 7 characters.");
    std::vector<std::uint8_t> area;
    area.reserve(lines.size() + 2);
    area.push_back(0xFF);
    area.insert(area.end(), lines.begin(), lines.end());
    area.push_back(0xFF);
    if (!m.write(start, area.data(), area.size()).stored)
        return refused("The program does not fit into the RAM.");
    const std::array<std::uint8_t, 4> pointers{static_cast<std::uint8_t>(end), static_cast<std::uint8_t>(end >> 8),
                                               static_cast<std::uint8_t>(start), static_cast<std::uint8_t>(start >> 8)};
    m.write(kBasicEnd, pointers.data(), pointers.size());   // FF03 end, FF05 MERGE
    std::array<std::uint8_t, 8> pass{};
    if (password) {
        pass[0] = 0xF5;
        for (std::size_t i = 0; i < password->size(); ++i) pass[i + 1] = static_cast<std::uint8_t>((*password)[i]);
    }
    m.write(kPassword, pass.data(), pass.size());
    const std::uint8_t flags = password ? static_cast<std::uint8_t>(m.peek(kPasswordFlags) | kPasswordOn)
                                        : static_cast<std::uint8_t>(m.peek(kPasswordFlags) & ~kPasswordOn);
    m.write(kPasswordFlags, &flags, 1);
    Loaded l;
    l.ok = true;
    l.start = start;
    l.end = static_cast<std::uint16_t>(end);
    return l;
}

std::string codeRefusal(const ProgramMemory& m, std::uint16_t address, std::size_t size) {
    if (size == 0) return "The file holds no code.";
    if (inRam(m, address, size)) return {};
    const std::uint32_t last = static_cast<std::uint32_t>(address) + size - 1;
    return "The code (" + hex(address) + "-" + hex(last) + ") does not fit into the RAM (" + hex(m.ramStart()) +
           "-&FFFF).";
}

Loaded loadCode(ProgramMemory& m, std::uint16_t address, const std::vector<std::uint8_t>& code) {
    if (std::string why = codeRefusal(m, address, code.size()); !why.empty()) return refused(std::move(why));
    const std::uint32_t last = static_cast<std::uint32_t>(address) + code.size() - 1;
    if (!m.write(address, code.data(), code.size()).stored) return refused("The code does not fit into the RAM.");
    Loaded l;
    l.ok = true;
    l.start = address;
    l.end = static_cast<std::uint16_t>(last);
    return l;
}

Loaded loadFile(ProgramMemory& m, const std::vector<std::uint8_t>& bytes, Wanted wanted,
                std::optional<std::uint16_t> address) {
    const ProgramFile f = read(bytes, wanted);
    if (!f.refusal.empty()) return refused(f.refusal);
    if (wanted == Wanted::Basic)
        return loadBasic(m, f.payload, f.hasPassword ? std::optional<std::string>(f.password) : std::nullopt);
    if (address) return loadCode(m, *address, f.payload);
    if (f.kind == Kind::TapeCode) return loadCode(m, f.startAddress, f.payload);
    return refused("Machine code without a header needs the address it goes to.");
}

std::vector<std::uint8_t> programArea(const ProgramMemory& m) {
    const std::uint16_t start = peek16(m, kBasicStart);
    const std::uint16_t end = peek16(m, kBasicEnd);
    if (!inRam(m, start, 1) || end < start || m.peek(start) != 0xFF || m.peek(end) != 0xFF) return {};
    std::vector<std::uint8_t> area;
    area.reserve(end - start + 1u);
    for (std::uint32_t a = start; a <= end; ++a) area.push_back(m.peek(static_cast<std::uint16_t>(a)));
    return area;
}

}  // namespace c1403::program
