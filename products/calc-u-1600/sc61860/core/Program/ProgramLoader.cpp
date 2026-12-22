#include "Program/ProgramLoader.hpp"

#include <algorithm>
#include <array>
#include <cstdio>

namespace c1403::program {

namespace {

std::uint16_t peek16(const ProgramMemory& m, std::uint16_t a) {
    return static_cast<std::uint16_t>(m.peek(a) | (m.peek(static_cast<std::uint16_t>(a + 1)) << 8));
}

Loaded refused(std::string why) {
    Loaded l;
    l.refusal = std::move(why);
    return l;
}

bool inRam(const ProgramMemory& m, std::uint32_t first, std::size_t size) {
    return first >= m.ramStart() && first + size <= m.ramEnd();
}

}  // namespace

std::string hex(std::uint32_t a) {
    char b[8];
    std::snprintf(b, sizeof b, "&%04X", static_cast<unsigned>(a));
    return b;
}

Loaded loadBasic(ProgramMemory& m, const std::vector<std::uint8_t>& lines, const std::optional<std::string>& password) {
    const SystemRam& sys = m.systemRam();
    const std::uint16_t start = peek16(m, sys.basicStart);
    const std::uint16_t variables = peek16(m, sys.variables);
    const std::uint32_t end = static_cast<std::uint32_t>(start) + 1 + lines.size();
    if (!inRam(m, start, 1) || start >= variables)
        return refused("The BASIC start pointer (" + hex(start) + ") does not point into the BASIC area.");
    if (end >= variables) {
        const std::size_t room = variables - start - 2;   // between the two markers
        return refused("The program needs " + std::to_string(lines.size()) + " bytes; the BASIC area has room for " +
                       std::to_string(room) + ".");
    }
    if (password && password->size() > 7) return refused("The password has more than 7 characters.");
    // The lines between the two FF markers.
    std::vector<std::uint8_t> area(lines.size() + 2, 0xFF);
    std::copy(lines.begin(), lines.end(), area.begin() + 1);
    if (!m.write(start, area.data(), area.size()).stored)
        return refused("The program does not fit into the RAM.");
    const std::array<std::uint8_t, 2> endPointer{static_cast<std::uint8_t>(end), static_cast<std::uint8_t>(end >> 8)};
    m.write(sys.basicEnd, endPointer.data(), endPointer.size());
    if (sys.mergeStart) {
        const std::array<std::uint8_t, 2> merge{static_cast<std::uint8_t>(start), static_cast<std::uint8_t>(start >> 8)};
        m.write(sys.mergeStart, merge.data(), merge.size());
    }
    std::array<std::uint8_t, 8> pass{};
    if (password) {
        pass[0] = 0xF5;
        for (std::size_t i = 0; i < password->size(); ++i) pass[i + 1] = static_cast<std::uint8_t>((*password)[i]);
    }
    m.write(sys.password, pass.data(), pass.size());
    const std::uint8_t was = m.peek(sys.passwordFlags);
    const std::uint8_t flags = password ? static_cast<std::uint8_t>(was | SystemRam::kPasswordOn)
                                        : static_cast<std::uint8_t>(was & ~SystemRam::kPasswordOn);
    m.write(sys.passwordFlags, &flags, 1);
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
    return "The code (" + hex(address) + "-" + hex(last) + ") does not fit into the RAM (" + hex(m.ramStart()) + "-" +
           hex(m.ramEnd() - 1) + ").";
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

std::optional<std::uint16_t> codeAddress(const ProgramFile& f, std::optional<std::uint16_t> chosen) {
    if (chosen) return chosen;
    if (f.kind == Kind::Code) return f.loadAddress;
    return std::nullopt;
}

Loaded loadFile(ProgramMemory& m, const std::vector<std::uint8_t>& bytes, Wanted wanted,
                std::optional<std::uint16_t> address) {
    const ProgramFile f = read(bytes, wanted, m.basic());
    if (!f.refusal.empty()) return refused(f.refusal);
    if (wanted == Wanted::Basic)
        return loadBasic(m, f.payload, f.hasPassword ? std::optional<std::string>(f.password) : std::nullopt);
    if (const std::optional<std::uint16_t> at = codeAddress(f, address)) {
        Loaded l = loadCode(m, *at, f.payload);
        l.entry = f.entry;
        return l;
    }
    return refused("Machine code without a header needs the address it goes to.");
}

std::vector<std::uint8_t> programArea(const ProgramMemory& m) {
    const std::uint16_t start = peek16(m, m.systemRam().basicStart);
    const std::uint16_t end = peek16(m, m.systemRam().basicEnd);
    if (!inRam(m, start, 1) || end < start || m.peek(start) != 0xFF || m.peek(end) != 0xFF) return {};
    std::vector<std::uint8_t> area;
    area.reserve(end - start + 1u);
    for (std::uint32_t a = start; a <= end; ++a) area.push_back(m.peek(static_cast<std::uint16_t>(a)));
    return area;
}

CodeAdvice codeAdvice(const ProgramMemory& m, std::uint16_t start, std::uint16_t end,
                      std::optional<std::uint16_t> entry) {
    CodeAdvice a;
    a.callCommand = "CALL " + hex(entry.value_or(start));
    a.callNote = entry ? "auto-run address from the file header"
                       : "start of the code -- assumes the entry point is its first byte";
    const SystemRam& sys = m.systemRam();
    const std::uint32_t lowest = m.ramStart() + static_cast<std::uint32_t>(sys.basicOffset);   // the default BASIC start
    const std::uint16_t basic = peek16(m, sys.basicStart);
    const std::uint16_t variables = peek16(m, sys.variables);
    // The empty program NEW leaves takes two bytes: its start and end markers.
    const std::uint32_t moved = static_cast<std::uint32_t>(end) + 1u;
    if (basic < lowest || variables <= basic) {
        a.newNote = "The BASIC pointers frame no BASIC area yet, so there is no advice on keeping BASIC off the "
                    "code.";
    } else if (start < lowest) {
        a.newNote = "The code lies in " + hex(m.ramStart()) + "-" + hex(lowest - 1) +
                    ", where the ROM keeps copies of its system variables; load it at " + hex(lowest) + " or higher.";
    } else if (end < basic) {
        a.newNote = "BASIC starts at " + hex(basic) + ", after the code, so it does not reach it.";
    } else if (moved + 2u <= variables) {
        char poke[32];
        std::snprintf(poke, sizeof poke, "POKE &%04X,&%02X,&%02X", static_cast<unsigned>(sys.basicStart),
                      static_cast<unsigned>(moved & 0xFF), static_cast<unsigned>(moved >> 8));
        a.newCommand = poke;
        a.newNote = "Type it in RUN mode, then NEW in PRO mode (it erases the BASIC program): BASIC then starts "
                    "right after the code, at " + hex(moved) + ".";
    } else {
        a.newNote = "The code reaches the variables (from " + hex(variables) +
                    "), so no BASIC start keeps BASIC off it.";
    }
    return a;
}

}  // namespace c1403::program
