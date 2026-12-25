#include "Debug/Inspect/Inspector1350.hpp"

#include <utility>

#include "formats/TextFormat.hpp"
#include "formats/TextTable.hpp"

namespace c1403 {

namespace {

using calcu::formats::addNote;
using calcu::formats::fmt;
using calcu::formats::range;
using calcu::formats::sizeLabel;
using calcu::formats::TextTable;
using R = TextTable::Align;

constexpr std::uint32_t kFixed = 0x6C30;       // fixed variables Z…A, 6C30-6CFF
constexpr std::uint32_t kSystem = 0x6D00;      // buffers, FOR stack, system cells, RESERVE keys, to 6FFF
constexpr std::uint32_t kRamFlags = 0x6F00;
constexpr std::uint8_t kMemC = 0x10;           // of kRamFlags
constexpr std::uint32_t kForLevel = 0x6F2B;
constexpr std::uint32_t kGosubLevel = 0x6F2C;  // the low byte of a pointer into the GOSUB stack
constexpr std::uint32_t kGosubStack = 0x7090;  // GOSUB return addresses 1-10, in the display RAM
constexpr std::uint8_t kGosubEmpty = 0x90;

std::string decodeRamFlags(std::uint8_t v) {
    std::string s = v & 0x02 ? "RAM from 2000" : v & 0x04 ? "RAM from 4000" : v & 0x08 ? "RAM from 6000" : "not set";
    s += v & kMemC ? ", MEM \"C\"" : ", MEM \"B\"";
    if (v & 0x01) s += ", protected";
    return s;
}

std::string decodeMode(std::uint8_t v) { return v & 0x80 ? "Japanese model" : "export model"; }

std::string decodeAngle(std::uint8_t v) {
    switch (v & 0x07) {
    case 0x01: return "DEGREE";
    case 0x02: return "RADIAN";
    case 0x04: return "GRAD";
    default: return "not set";
    }
}

} // namespace

Inspector1350::Inspector1350(const Board1350& board, const SystemRam& sys, std::function<Port11Plugs()> plugs)
    : Sc61860Inspector(board, Board1350::kRamStart, sys,
                       Layout{kFixed, kSystem, Board1350::kRamEnd - 1, 0x7000, "System RAM",
                              "buffers, FOR stack, system RAM, RESERVE keys", 5, "RAM Header", "RAM header"},
                       std::move(plugs)),
      board1350_(board) {}

// MEM "C" needs a card: without one the ROM refuses it.
std::uint32_t Inspector1350::variablesEnd() const {
    return ramStart() < Board1350::kRamStart && (peek(kRamFlags) & kMemC) ? Board1350::kRamStart : kFixed;
}

bool Inspector1350::merged() const { return word(sys_.mergeStart) != word(sys_.basicStart); }

// ── Pointers ─────────────────────────────────────────────────────────────

std::vector<std::string> Inspector1350::pointers() const {
    TextTable t({"Name", "Addr", "Value", "Meaning"});
    t.addSpan("Program");
    pointer(t, "Start", sys_.basicStart, "BASIC start: the FF start marker");
    pointer(t, "End", sys_.basicEnd, "BASIC end: the FF end marker");
    pointer(t, "Merged", sys_.mergeStart, "start of the last merged block");
    pointer(t, "Running", 0x6F1C, "start of the block edited and run");
    pointer(t, "Statement", 0x7498, "where the program last stopped");
    pointer(t, "CONT", 0x749A, "the next statement after BREAK");
    pointer(t, "Error", 0x749C, "where the last error was");
    pointer(t, "DATA", 0x6F22, "the next DATA item for READ");

    t.addSpan("Variables and stacks");
    pointer(t, "Variables", sys_.variables,
            variablesEnd() == kFixed ? "lowest array or two-letter variable; 6C30: none"
                                     : "lowest array or two-letter variable; 6000: none");
    byte(t, "FOR", kForLevel, "", forLevel);
    byte(t, "GOSUB", kGosubLevel, "", [](std::uint8_t v) { return gosubLevel(v, kGosubEmpty); });

    t.addSpan("Mode and system");
    byte(t, "RAM", kRamFlags, "", decodeRamFlags);
    byte(t, "Model", 0x6F16, "", decodeMode);
    byte(t, "Angle", 0x787C, "", decodeAngle);
    pointer(t, "WAIT", 0x70B3, "WAIT n: n");
    byte(t, "Password", sys_.passwordFlags, "", password);

    computed(t);
    return t.render();
}

// ── Inventory ────────────────────────────────────────────────────────────

std::vector<std::string> Inspector1350::inventory() const {
    TextTable t({"Memory", "Kind", "Size", "Seen at", "Holds"}, {R::Left, R::Left, R::Right, R::Left, R::Left});
    t.addSpan("Built in");
    t.addRow({"CPU ROM", "ROM", "8K", "0000–1FFF", "the SC61860A13's mask ROM"});
    t.addRow({"BASIC ROM", "ROM", "32K", "8000–FFFF", "BASIC, the keyword table, the character generator"});
    t.addRow({"RAM", "RAM", "4K", "6000–6FFF", ""});
    for (std::uint32_t i = 0; i < 5; ++i) {
        const std::uint32_t at = 0x7000 + i * kDisplayDriverStep;
        t.addRow({fmt("Display RAM %u", unsigned(i + 1)), "RAM", "192 B", range(at, at + 0xBF),
                  i == 0   ? "LCD, GOSUB stack, ROM scratch"
                  : i == 4 ? "LCD, status, ROM scratch"
                           : "LCD, ROM scratch"});
    }
    t.addRow({"Internal RAM", "RAM", "96 B", "(00–5F)", "the SC61860's registers and work area"});

    t.addSpan("Module slot");
    if (const std::uint32_t start = ramStart(); start < Board1350::kRamStart)
        t.addRow({"RAM card", "RAM", sizeLabel(Board1350::kRamStart - start), range(start, Board1350::kRamStart - 1), ""});
    else
        t.addRow({"(empty)"});

    t.addSpan("11-pin port");
    if (plugs_().printer) t.addRow({"CE-126P", "printer"});
    else t.addRow({"(nothing plugged in)"});
    return t.render();
}

// ── SC61860 View ─────────────────────────────────────────────────────────

std::vector<std::string> Inspector1350::sc61860() const {
    constexpr std::uint32_t kCard = Board1350::kCardStart, kRam = Board1350::kRamStart;
    const std::uint32_t start = ramStart();
    TextTable t({"Space", "Answers"});
    t.addRow({"0000–1FFF", "CPU ROM"});
    if (start == kRam) {
        t.addRow({range(kCard, kRam - 1), "open bus"});
    } else {
        if (start > kCard) t.addRow({range(kCard, start - 1), "image of the RAM card"});
        t.addRow({range(start, kRam - 1), fmt("RAM card (%s)", sizeLabel(kRam - start).c_str())});
    }
    t.addRow({"6000–6FFF", "RAM (4K)"});
    t.addRow({"7000–79FF", "display RAM: five drivers, 192 B each"});
    t.addRow({"7A00–7DFF", "open bus"});
    t.addRow({"7E00–7FFF", "key strobes (write only)"});
    t.addRow({"8000–FFFF", "BASIC ROM"});
    std::vector<std::string> out = t.render();

    // GOSUB's return addresses: 6F2C points after the newest.
    out.push_back("");
    const std::uint8_t level = peek(kGosubLevel);
    const int depth = gosubDepth(level, kGosubEmpty);
    if (depth < 0) {
        out.push_back(fmt("GOSUB stack: 6F2C = %02X, not a level", level));
        return out;
    }
    TextTable s({"Level", "At", "Returns to"});
    for (int n = depth; n >= 1; --n) {
        const std::uint32_t at = kGosubStack + 2u * unsigned(n - 1);
        s.addRow({fmt("%d", n), fmt("%04X", unsigned(at)), fmt("%04X", word(at))});
    }
    if (!s.empty()) {
        std::vector<std::string> st = s.render();
        out.insert(out.end(), st.begin(), st.end());
    }
    addNote(out, fmt("GOSUB stack depth %d of %d (6F2C = %02X).", depth, kGosubLevels, level));
    return out;
}

} // namespace c1403
