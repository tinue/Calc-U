#include "Debug/Inspect/Inspector1261.hpp"

#include <utility>

#include "formats/TextFormat.hpp"
#include "formats/TextTable.hpp"

namespace c1403 {

namespace {

using calcu::formats::addNote;
using calcu::formats::fmt;
using calcu::formats::TextTable;
using R = TextTable::Align;

constexpr std::uint32_t kFixed = 0x6500;       // fixed variables Z…A, 6500-65CF
constexpr std::uint32_t kReserveKeys = 0x65D0; // the texts of the RESERVE keys, 65D0-65FF
constexpr std::uint32_t kSystem = 0x6600;      // system cells, buffers, stacks, to 67FF
constexpr std::uint32_t kGosubLevel = 0x66F4;  // the low byte of a pointer into the GOSUB stack
constexpr std::uint32_t kGosubStack = 0x6683;  // GOSUB return addresses 1-10
constexpr std::uint8_t kGosubEmpty = 0x83;

std::string decodeMode(std::uint8_t v) {
    switch (v & 0x0B) {
    case 0x01: return "RESERVE";
    case 0x02: return "PRO";
    case 0x08: return "RUN";
    default: return "not set";
    }
}

std::string decodeAngle(std::uint8_t v) {
    switch (v & 0x07) {
    case 0x01: return "DEGREE";
    case 0x02: return "RADIAN";
    case 0x04: return "GRAD";
    default: return "not set";
    }
}

std::string decodePrintLprint(std::uint8_t v) { return v & 0x08 ? "PRINT prints" : "PRINT shows"; }

} // namespace

Inspector1261::Inspector1261(const Board1261& board, const SystemRam& sys, std::function<Port11Plugs()> plugs)
    : Sc61860Inspector(board, Board1261::kRamStart, sys,
                       Layout{.fixed = kFixed, .system = kSystem, .ramEnd = Board1261::kRamEnd - 1, .displayRam = 0x2000,
                              .systemTitle = "System RAM", .systemHolds = "system RAM, buffers, GOSUB and FOR stacks",
                              .displayDrivers = 2,
                              .smallTitle = "Simulation Programs", .smallHolds = "easy simulation programs",
                              .work = kReserveKeys, .workHolds = "RESERVE keys", .displayStep = 0x800},
                       std::move(plugs)) {}

bool Inspector1261::merged() const { return word(sys_.mergeStart) != word(sys_.basicStart); }

// ── Pointers ─────────────────────────────────────────────────────────────

std::vector<std::string> Inspector1261::pointers() const {
    TextTable t({"Name", "Addr", "Value", "Meaning"});
    t.addSpan("Program");
    pointer(t, "Start", sys_.basicStart, "BASIC start: the FF start marker");
    pointer(t, "End", sys_.basicEnd, "BASIC end: the FF end marker");
    pointer(t, "Merged", sys_.mergeStart, "start of the last merged block");
    pointer(t, "Running", 0x661B, "start of the block being run");
    pointer(t, "Statement", 0x6700, "where the program last stopped");
    pointer(t, "CONT", 0x6702, "the next statement after BREAK");
    pointer(t, "Error", 0x6704, "where the last error was");
    pointer(t, "DATA", 0x66FE, "the next DATA item for READ");

    t.addSpan("Variables and stacks");
    pointer(t, "Variables", sys_.variables, "lowest array or two-letter variable; 6500: none");
    byte(t, "FOR", 0x66F3, "", forLevel);
    byte(t, "GOSUB", kGosubLevel, "", [](std::uint8_t v) { return gosubLevel(v, kGosubEmpty); });

    t.addSpan("Mode and system");
    byte(t, "Mode", 0x203C, "", decodeMode);
    byte(t, "Angle", 0x207C, "", decodeAngle);
    pointer(t, "WAIT", 0x66E5, "WAIT n: n");
    byte(t, "PRINT=LPRINT", 0x66D7, "", decodePrintLprint);
    byte(t, "Password", sys_.passwordFlags, "", password);

    computed(t);
    return t.render();
}

// ── Inventory ────────────────────────────────────────────────────────────

std::vector<std::string> Inspector1261::inventory() const {
    TextTable t({"Memory", "Kind", "Size", "Seen at", "Holds"}, {R::Left, R::Left, R::Right, R::Left, R::Left});
    t.addSpan("Built in");
    t.addRow({"CPU ROM", "ROM", "8K", "0000–1FFF", "the SC61860A11's mask ROM"});
    t.addRow({"BASIC ROM", "ROM", "32K", "8000–FFFF", "BASIC, the keyword table, the character generator"});
    t.addRow({"RAM", "RAM", "10K", "4000–67FF", ""});
    t.addRow({"Display RAM 1", "RAM", "192 B", "2000–20BF", "LCD left half, status, ROM scratch"});
    t.addRow({"Display RAM 2", "RAM", "192 B", "2800–28BF", "LCD right half, ROM scratch"});
    t.addRow({"Internal RAM", "RAM", "96 B", "(00–5F)", "the SC61860's registers and work area"});

    t.addSpan("11-pin port");
    if (plugs_().printer) t.addRow({"CE-126P", "printer"});
    else t.addRow({"(nothing plugged in)"});
    return t.render();
}

// ── SC61860 View ─────────────────────────────────────────────────────────

std::vector<std::string> Inspector1261::sc61860() const {
    TextTable t({"Space", "Answers"});
    t.addRow({"0000–1FFF", "CPU ROM"});
    t.addRow({"2000–27FF", "display RAM 1 (192 B)"});
    t.addRow({"2800–2FFF", "display RAM 2 (192 B)"});
    t.addRow({"3000–3FFF", "images of the display RAM"});
    t.addRow({"4000–67FF", "RAM (10K)"});
    t.addRow({"6800–7FFF", "open bus"});
    t.addRow({"8000–FFFF", "BASIC ROM"});
    std::vector<std::string> out = t.render();

    // GOSUB's return addresses: 66F4 points after the newest.
    out.push_back("");
    const std::uint8_t level = peek(kGosubLevel);
    const int depth = gosubDepth(level, kGosubEmpty);
    if (depth < 0) {
        out.push_back(fmt("GOSUB stack: 66F4 = %02X, not a level", level));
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
    addNote(out, fmt("GOSUB stack depth %d of %d (66F4 = %02X).", depth, kGosubLevels, level));
    return out;
}

} // namespace c1403
