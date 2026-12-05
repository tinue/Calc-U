#include "Debug/Inspect/Inspector1401.hpp"

#include <utility>

#include "formats/HexDump.hpp"
#include "formats/TextFormat.hpp"
#include "formats/TextTable.hpp"

namespace c1403 {

namespace {

using calcu::debugger::InspectorEntry;
using calcu::debugger::InspectorGroup;
using calcu::formats::addNote;
using calcu::formats::fmt;
using calcu::formats::range;
using calcu::formats::sizeLabel;
using calcu::formats::TextTable;
using calcu::formats::titled;
using R = TextTable::Align;

// The system area 46A0-47FF (PC-140x-System-RAM.md, PC-1401 / PC-1402).
constexpr std::uint32_t kStart = 0x46E1;       // BASIC start pointer, -> the FF start marker
constexpr std::uint32_t kEnd = 0x46E3;         // BASIC end pointer, -> the FF end marker
constexpr std::uint32_t kVariables = 0x46FC;   // lowest array or two-letter variable; 45D0 for none
constexpr std::uint32_t kFixed = 0x45D0;       // fixed variables Z…A, 45D0-469F
constexpr std::uint32_t kSystem = 0x46A0;      // system variables, buffers, FOR stack, to 47FF
constexpr std::uint32_t kRamEnd = 0x47FF;
constexpr std::uint32_t kGosubStack = 0x6068;  // GOSUB return addresses 1-10, in the display RAM
constexpr int kGosubLevels = 10;

struct ViewName {
    const char* name;
    const char* title;
    InspectorGroup group;
};
constexpr ViewName kViews[] = {
    {"pointers", "Pointers", InspectorGroup::Pill},
    {"inventory", "Inventory", InspectorGroup::Memory},
    {"sc61860", "SC61860 View", InspectorGroup::Memory},
    {"basic", "BASIC Area", InspectorGroup::Memory},
    {"dump-basic", "BASIC Area", InspectorGroup::Dump},
    {"dump-program", "Program", InspectorGroup::Dump},
    {"dump-system", "System RAM", InspectorGroup::Dump},
    {"dump-display", "Display RAM", InspectorGroup::Dump},
    {"dump-iram", "Internal RAM", InspectorGroup::Dump},
};

const ViewName* viewNamed(const std::string& name) {
    for (const ViewName& v : kViews)
        if (name == v.name) return &v;
    return nullptr;
}

// 46F3 = 06 + 18·n: n open FOR loops (06 empty, 5 at most).
std::string decodeForLevel(std::uint8_t v) {
    if (v < 6 || v > 6 + 18 * 5 || (v - 6) % 18 != 0) return "not set";
    const int n = (v - 6) / 18;
    return fmt("%d open FOR loop%s of 5", n, n == 1 ? "" : "s");
}
// 46F4 = 68 + 2·n: n GOSUB levels, the low byte of a pointer into 6068….
int gosubLevel(std::uint8_t v) {
    if (v < 0x68 || v > 0x68 + 2 * kGosubLevels || (v - 0x68) % 2 != 0) return -1;
    return (v - 0x68) / 2;
}
std::string decodeGosubLevel(std::uint8_t v) {
    const int n = gosubLevel(v);
    return n < 0 ? std::string("not set") : fmt("%d GOSUB level%s of 10", n, n == 1 ? "" : "s");
}
std::string decodePassword(std::uint8_t v) { return v & 0x20 ? "protected" : "not protected"; }
std::string decodePrinter(std::uint8_t v) {
    if (v == 0) return "connected and on";
    if (v == 15) return "off or absent";
    return "";
}

} // namespace

Inspector1401::Inspector1401(const Board1401& board, std::function<Port11Plugs()> plugs)
    : board_(board), base_(board.ramStart()), plugs_(std::move(plugs)) {}

bool Inspector1401::pointersValid() const {
    const std::uint32_t start = word(kStart), end = word(kEnd), vars = word(kVariables);
    return start >= base_ && start < end && end < vars && vars <= kFixed;
}

std::vector<InspectorEntry> Inspector1401::menu() const {
    std::vector<InspectorEntry> out;
    for (const ViewName& v : kViews)
        out.push_back({v.name, v.title, v.group, std::string(v.name) != "dump-program" || pointersValid()});
    return out;
}

std::optional<std::vector<std::string>> Inspector1401::view(const std::string& name) const {
    const ViewName* v = viewNamed(name);
    if (!v) return std::nullopt;
    const std::string n = v->name;
    if (n == "pointers") return titled(v->title, pointers());
    if (n == "inventory") return titled(v->title, inventory());
    if (n == "sc61860") return titled(v->title, sc61860());
    if (n == "basic") return titled(v->title, basicArea());
    if (n == "dump-basic") return dump(v->title, base_, kFixed - 1);
    if (n == "dump-program") {
        if (!pointersValid()) return titled(v->title, {"The BASIC pointers are not set."});
        return dump(v->title, word(kStart), word(kEnd));
    }
    if (n == "dump-system") return dump(v->title, kFixed, kRamEnd);
    if (n == "dump-display") return dump(v->title, 0x6000, 0x60BF);
    return titled("Internal RAM 00–5F",
                  calcu::formats::hexDump(0, 0x5F, [&](std::uint32_t a) { return board_.cpu().ram(std::uint8_t(a)); }, 2));
}

// ── Pointers ─────────────────────────────────────────────────────────────

std::vector<std::string> Inspector1401::pointers() const {
    TextTable t({"Name", "Addr", "Value", "Meaning"});
    using Decode = std::string (*)(std::uint8_t);
    auto byte = [&](const char* name, std::uint32_t a, const char* note, Decode d = nullptr) {
        const std::uint8_t v = peek(a);
        std::string meaning = note;
        if (d) {
            const std::string decoded = d(v);
            if (!decoded.empty()) meaning = meaning.empty() ? decoded : meaning + ": " + decoded;
        }
        t.addRow({name, fmt("%04X", unsigned(a)), fmt("%02X", v), meaning});
    };
    auto ptr = [&](const char* name, std::uint32_t a, const char* note) {
        t.addRow({name, fmt("%04X", unsigned(a)), fmt("%04X", word(a)), note});
    };

    t.addSpan("Program");
    ptr("Start", kStart, "BASIC start: the FF start marker");
    ptr("End", kEnd, "BASIC end: the FF end marker");
    ptr("Statement", 0x46B5, "just before the last executed statement");
    ptr("Cursor", 0x4700, "cursor after BREAK or an error");
    ptr("CONT", 0x4702, "the next statement after BREAK");

    t.addSpan("Variables and stacks");
    ptr("Variables", kVariables, "lowest array or two-letter variable; 45D0: none");
    ptr("Fixed", 0x46EB, "last used fixed variable, address − 1");
    ptr("INPUT", 0x46EE, "last variable read by INPUT, address − 1");
    byte("FOR", 0x46F3, "", decodeForLevel);
    byte("GOSUB", 0x46F4, "", decodeGosubLevel);

    t.addSpan("Mode and system");
    ptr("WAIT", 0x46E5, "WAIT n: n");
    byte("PRINT=LPRINT", 0x46D7, "PRINT=LPRINT flag");
    byte("Password", 0x46D9, "", decodePassword);
    byte("Printer", 0x46B8, "", decodePrinter);
    ptr("Buffer", 0x46B9, "into the input/output buffer (47B0 …)");

    t.addSpan("Computed");
    if (pointersValid()) {
        const int start = word(kStart), end = word(kEnd), vars = word(kVariables);
        t.addRow({"MEM", "", fmt("%d", vars - end - 1), "46FC − 46E3 − 1"});
        t.addRow({"Program", "", fmt("%d", end - start + 1), "46E1 … 46E3, both markers counted"});
        t.addRow({"Reserve", "", fmt("%d", start - int(base_)), fmt("machine-code reserve, %04X up to 46E1", unsigned(base_))});
        t.addRow({"Variables", "", fmt("%d", int(kFixed) - vars), "45D0 − 46FC"});
    } else {
        t.addRow({"—", "", "", "The BASIC pointers are not set."});
    }
    return t.render();
}

// ── Inventory ────────────────────────────────────────────────────────────

std::vector<std::string> Inspector1401::inventory() const {
    TextTable t({"Memory", "Kind", "Size", "Seen at", "Holds"}, {R::Left, R::Left, R::Right, R::Left, R::Left});
    t.addSpan("Built in");
    t.addRow({"CPU ROM", "ROM", "8K", "0000–1FFF", "the SC61860A08's mask ROM"});
    t.addRow({"BASIC ROM", "ROM", "32K", "8000–FFFF", "the SC613256: BASIC, the keyword table"});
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
    const std::uint8_t level = peek(0x46F4);
    const int depth = gosubLevel(level);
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

// ── BASIC Area ───────────────────────────────────────────────────────────

std::vector<std::string> Inspector1401::basicArea() const {
    TextTable t({"Address", "Size", "Holds"}, {R::Left, R::Right, R::Left});
    auto row = [&](std::uint32_t lo, std::uint32_t hi, const std::string& what) {
        if (hi >= lo) t.addRow({range(lo, hi), sizeLabel(hi - lo + 1), what});
    };
    const bool valid = pointersValid();
    if (valid) {
        const std::uint32_t start = word(kStart), end = word(kEnd), vars = word(kVariables);
        row(base_, start - 1, "machine-code reserve");
        row(start, end, "program (46E1 … 46E3)");
        row(end + 1, vars - 1, "free");
        row(vars, kFixed - 1, "arrays and two-letter variables (46FC …)");
    } else {
        row(base_, kFixed - 1, "program and variables (the pointers are not set)");
    }
    row(kFixed, kSystem - 1, "fixed variables Z … A");
    row(kSystem, kRamEnd, "system RAM, buffers, FOR stack");
    std::vector<std::string> out = t.render();
    if (valid)
        addNote(out, fmt("RAM base %04X; MEM %d bytes free.", unsigned(base_), int(word(kVariables)) - int(word(kEnd)) - 1));
    else
        addNote(out, fmt("RAM base %04X.", unsigned(base_)));
    return out;
}

// ── Dumps ────────────────────────────────────────────────────────────────

std::vector<std::string> Inspector1401::dump(const std::string& title, std::uint32_t lo, std::uint32_t hi) const {
    return titled(title + " " + range(lo, hi), calcu::formats::hexDump(lo, hi, [this](std::uint32_t a) { return peek(a); }));
}

} // namespace c1403
