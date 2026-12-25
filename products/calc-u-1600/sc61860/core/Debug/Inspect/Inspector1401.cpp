#include "Debug/Inspect/Inspector1401.hpp"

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

// The system area 46A0-47FF (PC-140x-System-RAM.md, PC-1401 / PC-1402).
constexpr std::uint32_t kFixed = 0x45D0;       // fixed variables Z…A, 45D0-469F
constexpr std::uint32_t kFixed1421 = 0x4580;   // the PC-1421's, 4580-464F
constexpr std::uint32_t kFinancial = 0x4650;   // its financial functions' work cells and flags, 4650-469F
constexpr std::uint32_t kSystem = 0x46A0;      // system variables, buffers, FOR stack, to 47FF
constexpr std::uint32_t kRamEnd = 0x47FF;
constexpr std::uint32_t kGosubLevel = 0x46F4;  // the low byte of a pointer into the GOSUB stack
constexpr std::uint32_t kGosubStack = 0x6068;  // GOSUB return addresses 1-10, in the display RAM
constexpr std::uint8_t kGosubEmpty = 0x68;

std::string decodePrinter(std::uint8_t v) {
    if (v == 0) return "connected and on";
    if (v == 15) return "off or absent";
    return "";
}

} // namespace

Inspector1401::Inspector1401(const Board1401& board, const char* cpu, std::uint16_t ramStart, const SystemRam& sys,
                             bool financial, std::function<Port11Plugs()> plugs)
    : Sc61860Inspector(board, ramStart, sys,
                       financial ? Layout{.fixed = kFixed1421, .system = kSystem, .ramEnd = kRamEnd, .displayRam = 0x6000,
                                          .systemTitle = "System RAM", .systemHolds = "system RAM, buffers, FOR stack",
                                          .work = kFinancial, .workHolds = "financial work cells and flags"}
                                 : Layout{kFixed, kSystem, kRamEnd, 0x6000, "System RAM", "system RAM, buffers, FOR stack"},
                       std::move(plugs)),
      cpu_(cpu) {}

// ── Pointers ─────────────────────────────────────────────────────────────

std::vector<std::string> Inspector1401::pointers() const {
    TextTable t({"Name", "Addr", "Value", "Meaning"});
    t.addSpan("Program");
    pointer(t, "Start", sys_.basicStart, "BASIC start: the FF start marker");
    pointer(t, "End", sys_.basicEnd, "BASIC end: the FF end marker");
    pointer(t, "Statement", 0x46B5, "just before the last executed statement");
    pointer(t, "Cursor", 0x4700, "cursor after BREAK or an error");
    pointer(t, "CONT", 0x4702, "the next statement after BREAK");

    t.addSpan("Variables and stacks");
    pointer(t, "Variables", sys_.variables, fmt("lowest array or two-letter variable; %04X: none", unsigned(layout_.fixed)).c_str());
    pointer(t, "Fixed", 0x46EB, "last used fixed variable, address − 1");
    pointer(t, "INPUT", 0x46EE, "last variable read by INPUT, address − 1");
    byte(t, "FOR", 0x46F3, "", forLevel);
    byte(t, "GOSUB", kGosubLevel, "", [](std::uint8_t v) { return gosubLevel(v, kGosubEmpty); });

    t.addSpan("Mode and system");
    pointer(t, "WAIT", 0x46E5, "WAIT n: n");
    byte(t, "PRINT=LPRINT", 0x46D7, "PRINT=LPRINT flag");
    byte(t, "Password", sys_.passwordFlags, "", password);
    byte(t, "Printer", 0x46B8, "", decodePrinter);
    pointer(t, "Buffer", 0x46B9, "into the input/output buffer (47B0 …)");

    computed(t);
    return t.render();
}

// ── Inventory ────────────────────────────────────────────────────────────

std::vector<std::string> Inspector1401::inventory() const {
    TextTable t({"Memory", "Kind", "Size", "Seen at", "Holds"}, {R::Left, R::Left, R::Right, R::Left, R::Left});
    t.addSpan("Built in");
    t.addRow({"CPU ROM", "ROM", "8K", "0000–1FFF", fmt("the %s's mask ROM", cpu_)});
    t.addRow({"BASIC ROM", "ROM", "32K", "8000–FFFF", "BASIC, the keyword table"});
    t.addRow({"RAM", "RAM", sizeLabel(kRamEnd + 1 - base_), range(base_, kRamEnd), ""});
    t.addRow({"Display RAM", "RAM", "192 B", "6000–60BF", "LCD, status, GOSUB stack, ROM scratch"});
    t.addRow({"Internal RAM", "RAM", "96 B", "(00–5F)", "the SC61860's registers and work area"});

    t.addSpan("11-pin port");
    const Port11Plugs plugs = plugs_();
    if (!plugs.printer) t.addRow({"(nothing plugged in)"});
    else t.addRow({"CE-126P", "printer"});
    return t.render();
}

// ── SC61860 View ─────────────────────────────────────────────────────────

std::vector<std::string> Inspector1401::sc61860() const {
    TextTable t({"Space", "Answers"});
    t.addRow({"0000–1FFF", "CPU ROM"});
    if (base_ > 0x2000) t.addRow({range(0x2000, base_ - 1u), "open bus"});
    t.addRow({range(base_, kRamEnd), fmt("RAM (%s)", sizeLabel(kRamEnd + 1 - base_).c_str())});
    t.addRow({"4800–5FFF", "open bus"});
    t.addRow({"6000–60BF", "display RAM"});
    t.addRow({"60C0–7FFF", "images of the display RAM"});
    t.addRow({"8000–FFFF", "BASIC ROM"});
    std::vector<std::string> out = t.render();

    // GOSUB's return addresses: 46F4 points after the newest.
    out.push_back("");
    const std::uint8_t level = peek(kGosubLevel);
    const int depth = gosubDepth(level, kGosubEmpty);
    if (depth < 0) {
        out.push_back(fmt("GOSUB stack: 46F4 = %02X, not a level", level));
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
    addNote(out, fmt("GOSUB stack depth %d of %d (46F4 = %02X).", depth, kGosubLevels, level));
    return out;
}

} // namespace c1403
