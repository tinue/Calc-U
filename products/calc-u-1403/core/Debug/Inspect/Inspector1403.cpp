#include "Debug/Inspect/Inspector1403.hpp"

#include <initializer_list>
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

// The system RAM (PC-140x-System-RAM.md, PC-1403 / PC-1403H).
constexpr std::uint32_t kStart = 0xFF01;      // BASIC start pointer, → the FF start marker
constexpr std::uint32_t kEnd = 0xFF03;        // BASIC end pointer, → the FF end marker
constexpr std::uint32_t kMerge = 0xFF05;      // start of the last merged block
constexpr std::uint32_t kVariables = 0xFF07;  // newest array or two-letter variable; FB10 for none
constexpr std::uint32_t kFixed = 0xFB10;      // fixed variables Z…A, FB10–FBDF, whatever the RAM size
constexpr std::uint32_t kLargeSystem = 0xFBE0;
constexpr std::uint32_t kBasicOffset = 0x30;  // the start marker sits at RAM base + 30
constexpr std::uint32_t kBankStack = 0xFF72;  // the far call's bank stack: pointer to its last byte
constexpr std::uint32_t kBankFrames = 0xFF74; // 3-byte frames from here up, FF73 = empty
constexpr int kBankFramesFit = 7;             // FF74–FF88; nothing checks the depth
constexpr double kWaitTick = 16.95;           // ms per unit of WAIT n (FF47)

// The views by their short names, in bar order.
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
    {"dump-system", "Large System RAM", InspectorGroup::Dump},
    {"dump-small-system", "Small System RAM", InspectorGroup::Dump},
    {"dump-display", "Display RAM", InspectorGroup::Dump},
    {"dump-iram", "Internal RAM", InspectorGroup::Dump},
};

const ViewName* viewNamed(const std::string& name) {
    for (const ViewName& v : kViews)
        if (name == v.name) return &v;
    return nullptr;
}

// ── Decoders of the Pointers view ───────────────────────────────────────

// The names of the set bits of `v`, "—" for none; comma-separated, as the
// names have several words.
std::string bits(std::uint8_t v, std::initializer_list<std::pair<int, const char*>> names) {
    std::string s;
    for (const auto& [bit, name] : names)
        if (v & (1u << bit)) s += (s.empty() ? "" : ", ") + std::string(name);
    return s.empty() ? "—" : s;
}

std::string decodeProgramState(std::uint8_t v) {
    return bits(v, {{0, "halted"}, {1, "INPUT waits for a number"}, {2, "INPUT waits for a string"},
                    {3, "PRINT waits for ENTER"}, {4, "program active"}, {5, "BREAK requested"}});
}
std::string decodeStatementLoop(std::uint8_t v) {
    return bits(v, {{0, "single step"}, {1, "direct command"}, {2, "TRON"}, {3, "jump pending"}, {4, "start"},
                    {5, "END done"}, {6, "THEN"}, {7, "ON … GOTO"}});
}
std::string decodeVariableKind(std::uint8_t v) {
    if (v == 0x88) return "number";
    if (v == 0x00) return "fixed string (F5 + 7 characters)";
    return fmt("string of %u-byte elements", v);
}
// FF35 = 06 + 12h·n: n open FOR loops (06 empty, 60 full).
std::string decodeForLevel(std::uint8_t v) {
    if (v < 0x06 || v > 0x60 || (v - 0x06) % 0x12 != 0) return "not set";
    const int n = (v - 0x06) / 0x12;
    return fmt("%d open FOR loop%s of 5", n, n == 1 ? "" : "s");
}
// FF36 = AC + 2·n: n GOSUB levels (AC empty, C0 full).
std::string decodeGosubLevel(std::uint8_t v) {
    if (v < 0xAC || v > 0xC0 || (v - 0xAC) % 2 != 0) return "not set";
    const int n = (v - 0xAC) / 2;
    return fmt("%d GOSUB level%s of 10", n, n == 1 ? "" : "s");
}
std::string decodeMode(std::uint8_t v) {
    std::string s = v & 0x40 ? "TEXT" : "BASIC";
    if (v & 0x80) s += ", Japanese printer mode";
    return s;
}
std::string decodeFf12(std::uint8_t v) {
    return bits(v, {{0, "a failed select is not reported"}, {2, "output to the printer"}, {3, "PRINT=LPRINT"},
                    {7, "merged blocks"}});
}
std::string decodeFf13(std::uint8_t v) {
    return bits(v, {{1, "READ searches DATA"}, {2, "WAIT without argument"}, {3, "A() beyond Z"},
                    {4, "HEX result pending"}});
}
std::string decodePassword(std::uint8_t v) { return v & 0x20 ? "protected" : "not protected"; }
std::string decodeFf8b(std::uint8_t v) { return bits(v, {{0, "SHIFT lock"}, {2, "RENUM scan"}}); }
std::string decodeKeyFlags(std::uint8_t v) {
    return bits(v, {{0, "key held"}, {1, "auto-repeat"}, {2, "cursor blinks"}, {3, "no repeat"}, {4, "cursor shown"}});
}
std::string decodeInputLine(std::uint8_t v) {
    return bits(v, {{0, "result shown"}, {2, "program line in the buffer"}, {5, "editing"},
                    {6, "not a plain number"}});
}
std::string decodeRamSize(std::uint8_t v) {
    switch (v) {
    case 0x01: return "2 KB";
    case 0x02: return "4 KB";
    case 0x04: return "8 KB";
    case 0x08: return "16 KB";
    case 0x10: return "32 KB";
    default: return "not a size code";
    }
}
std::string decodeFf00(std::uint8_t v) {
    return bits(v, {{1, "16 KB packed image"}, {2, "8 KB packed image"}, {4, "cold start"}, {6, "INPUT# running"}});
}
std::string decodeFf11(std::uint8_t v) {
    if (v == 0x01) return "valid";
    if (v == 0x00) return "the variables are cleared at power-on";
    if (v < 0x80) return "the variable area is moved at power-on";
    return "MEMORY ALL CLEAR O.K.? at power-on";
}
std::string decodeFf57(std::uint8_t v) {
    return bits(v, {{2, "CE-126P ready"}, {3, "serial device answered"}, {4, "serial port open"}, {5, "serial error"}});
}
std::string decodeDriveLetter(std::uint8_t v) {
    return v >= 0x20 && v < 0x7F ? fmt("%c:", v) : std::string("—");
}

// The bank latch's value: the bank, and ACK in b7.
std::string latchText(std::uint8_t v) { return fmt("bank %02X%s", v & 0x0F, v & 0x80 ? ", ACK" : ""); }

// The ROM banks' contents (PC-1403-Memory-Map.md, ROM banks).
constexpr const char* kBankContents[4] = {"BASIC interpreter", "character generator, LCD output", "cold start",
                                          "matrix mode"};

} // namespace

Inspector1403::Inspector1403(const Board1403& board, std::size_t ramBytes, std::function<Port11Plugs()> plugs)
    : board_(board), base_(static_cast<std::uint16_t>(0x10000 - ramBytes)), plugs_(std::move(plugs)) {}

bool Inspector1403::pointersValid() const {
    const std::uint32_t start = word(kStart), end = word(kEnd), vars = word(kVariables);
    return start >= base_ + kBasicOffset && start < end && end < vars && vars <= kFixed;
}

std::vector<InspectorEntry> Inspector1403::menu() const {
    std::vector<InspectorEntry> out;
    for (const ViewName& v : kViews)
        out.push_back({v.name, v.title, v.group, std::string(v.name) != "dump-program" || pointersValid()});
    return out;
}

std::optional<std::vector<std::string>> Inspector1403::view(const std::string& name) const {
    const ViewName* v = viewNamed(name);
    if (!v) return std::nullopt;
    const std::string n = v->name;
    if (n == "pointers") return titled(v->title, pointers());
    if (n == "inventory") return titled(v->title, inventory());
    if (n == "sc61860") return titled(v->title, sc61860());
    if (n == "basic") return titled(v->title, basicArea());
    if (n == "dump-basic") return dump(v->title, base_ + kBasicOffset, kFixed - 1);
    if (n == "dump-program") {
        if (!pointersValid()) return titled(v->title, {"The BASIC pointers are not set."});
        return dump(v->title, word(kStart), word(kEnd));
    }
    if (n == "dump-system") return dump(v->title, kFixed, 0xFFFF);
    if (n == "dump-small-system") return dump(v->title, base_, base_ + kBasicOffset - 1);
    if (n == "dump-display") return dump(v->title, 0x3000, 0x30BF);
    // dump-iram: the SC61860's 96 bytes.
    std::vector<std::uint8_t> bytes;
    for (std::uint8_t a = 0; a < 0x60; ++a) bytes.push_back(board_.cpu().ram(a));
    std::vector<std::string> out = calcu::formats::hexDump(bytes, 0, 2);
    out.insert(out.begin(), "── Internal RAM 00–5F ──");
    return out;
}

// ── Pointers ─────────────────────────────────────────────────────────────

std::vector<std::string> Inspector1403::pointers() const {
    TextTable t({"Name", "Addr", "Value", "Meaning"});
    using Decode = std::string (*)(std::uint8_t);
    auto byte = [&](const char* name, std::uint32_t a, const char* note, Decode d = nullptr) {
        const std::uint8_t v = peek(a);
        std::string meaning = note;
        if (d) meaning = meaning.empty() ? d(v) : meaning + ": " + d(v);
        t.addRow({name, fmt("%04X", unsigned(a)), fmt("%02X", v), meaning});
    };
    auto ptr = [&](const char* name, std::uint32_t a, const char* note) {
        t.addRow({name, fmt("%04X", unsigned(a)), fmt("%04X", word(a)), note});
    };
    auto iram = [&](const char* name, std::uint8_t a, Decode d) {
        const std::uint8_t v = board_.cpu().ram(a);
        t.addRow({name, fmt("(%02X)", a), fmt("%02X", v), d(v)});
    };
    const Port11Plugs plugs = plugs_ ? plugs_() : Port11Plugs{};

    t.addSpan("Program");
    ptr("Start", kStart, "BASIC start: the FF start marker");
    ptr("End", kEnd, "BASIC end: the FF end marker");
    ptr("MERGE", kMerge, "start of the last merged block");
    ptr("Block", 0xFF98, "start of the merged block in use");
    ptr("Statement", 0xFF58, "end of the last finished statement (ERROR, BREAK, ↑/↓)");
    ptr("Halted at", 0xFF65, "where CONT and ↓ continue a halted program");
    ptr("DATA", 0xFF2C, "RESTORE/READ pointer");

    t.addSpan("Interpreter (internal RAM)");
    iram("State", 0x35, decodeProgramState);
    iram("Loop", 0x36, decodeStatementLoop);
    {
        const std::uint16_t line = static_cast<std::uint16_t>(board_.cpu().ram(0x3C) << 8 | board_.cpu().ram(0x3D));
        // The loop keeps its line there only while a program runs: (35) b4
        // active, b0 not halted.
        const std::uint8_t state = board_.cpu().ram(0x35);
        t.addRow({"Line", "(3C)", fmt("%04X", line),
                  (state & 0x11) == 0x10 ? fmt("line %u", line) : std::string("the running program's line number")});
        const std::uint16_t text = static_cast<std::uint16_t>(board_.cpu().ram(0x38) | board_.cpu().ram(0x39) << 8);
        t.addRow({"Text", "(38)", fmt("%04X", text), "text pointer"});
    }

    t.addSpan("Variables and stacks");
    ptr("Variables", kVariables, "newest array or two-letter variable; FB10: none");
    ptr("Top", 0xFF1C, "top of the variable area");
    ptr("LET", 0xFF2E, "last variable assigned, address − 1");
    byte("Kind", 0xFF30, "", decodeVariableKind);
    ptr("INPUT", 0xFF31, "last variable read by INPUT or AREAD, address − 1");
    byte("FOR", 0xFF35, "", decodeForLevel);
    byte("GOSUB", 0xFF36, "", decodeGosubLevel);
    byte("Values", 0xFF37, "evaluator value stack, page FD (C0 empty)");
    byte("Operators", 0xFF38, "evaluator operator stack, page 30 (40 empty)");

    t.addSpan("Mode and system");
    byte("Mode", 0xFF16, "", decodeMode);
    byte("Output", 0xFF12, "", decodeFf12);
    byte("Flags", 0xFF13, "", decodeFf13);
    {
        const std::uint16_t n = word(0xFF47);
        t.addRow({"WAIT", "FF47", fmt("%04X", n), fmt("PRINT pauses %u × 16.95 ms = %.0f ms", n, n * kWaitTick)});
    }
    byte("Password", 0xFF14, "", decodePassword);
    byte("Keys", 0xFF8B, "", decodeFf8b);
    byte("Key flags", 0xFF54, "", decodeKeyFlags);
    byte("Input line", 0xFF55, "", decodeInputLine);
    byte("RAM size", 0xFF1F, "", decodeRamSize);
    byte("System", 0xFF00, "", decodeFf00);

    t.addSpan("Power-on");
    byte("Variable area", 0xFF11, "", decodeFf11);
    byte("Check flags", 0xFF15, "10 after ALL RESET; b5–b7: the prompt");
    byte("Off marker", base_ + 0x24, "copy of FF1E: A5 or 5A after an orderly power-off");
    {
        std::string sig;
        bool intact = true, packed = true;
        for (std::uint32_t i = 0; i < 6; ++i) {
            const std::uint8_t b = peek(base_ + i);
            sig += fmt(i ? " %02X" : "%02X", b);
            intact = intact && b == 0x20 + i;
            packed = packed && b == 0x10 + i;
        }
        t.addRow({"Signature", fmt("%04X", unsigned(base_)), sig,
                  intact ? "intact" : packed ? "a packed image" : "missing: MEMORY ALL CLEAR O.K.? at power-on"});
    }

    if (plugs.printer || plugs.ce140f || plugs.hostDrive) {
        t.addSpan("11-pin port");
        byte("Devices", 0xFF57, "", decodeFf57);
        byte("Scratch", 0xFF94, "flags of the 11-pin and CE-140F code");
        if (plugs.ce140f || plugs.hostDrive) {
            byte("File", 0xFF96, "file number of the current PRINT# / INPUT#");
            byte("FILES", 0xFF97, "drive of the last FILES", decodeDriveLetter);
        }
    }

    t.addSpan("Computed");
    if (pointersValid()) {
        const int start = word(kStart), end = word(kEnd), vars = word(kVariables);
        t.addRow({"MEM", "", fmt("%d", vars - end - 1), "FF07 − FF03 − 1"});
        t.addRow({"Program", "", fmt("%d", end - start + 1), "FF01 … FF03, both markers counted"});
        t.addRow({"Reserve", "", fmt("%d", start - int(base_ + kBasicOffset)),
                  fmt("machine-code reserve, %04X up to FF01", unsigned(base_ + kBasicOffset))});
        t.addRow({"Variables", "", fmt("%d", int(kFixed) - vars), "FB10 − FF07"});
    } else {
        t.addRow({"—", "", "", "The BASIC pointers are not set."});
    }
    return t.render();
}

// ── Inventory ────────────────────────────────────────────────────────────

std::vector<std::string> Inspector1403::inventory() const {
    const bool big = base_ == 0x8000;
    TextTable t({"Memory", "Kind", "Size", "Seen at", "Holds"}, {R::Left, R::Left, R::Right, R::Left, R::Left});
    t.addSpan("Built in");
    t.addRow({"CPU ROM", "ROM", "8K", "0000–1FFF", "the SC61860A31's mask ROM"});
    for (std::uint8_t b = 0; b < 4; ++b)
        t.addRow({fmt("ROM bank %02X", 0x08 + b), "ROM", "16K", "4000–7FFF",
                  fmt("%s; 7FFE–7FFF = %02X %02X", kBankContents[b], board_.peek(0x7FFE, b), board_.peek(0x7FFF, b))});
    t.addRow({"RAM", "RAM", big ? "32K" : "8K", big ? "8000–FFFF" : "E000–FFFF",
              big ? "" : "again at 8000, A000 and C000"});
    t.addRow({"Display RAM", "RAM", "192 B", "3000–30BF", "LCD, status, ROM scratch; again at 3100"});
    t.addRow({"Internal RAM", "RAM", "96 B", "(00–5F)", "the SC61860's registers and work area"});
    t.addRow({"Gate array", "I/O", "", "3A00–3FFF", "EXT latch, bank latch, key strobes"});

    t.addSpan("11-pin port");
    const Port11Plugs plugs = plugs_ ? plugs_() : Port11Plugs{};
    if (!plugs.printer && !plugs.ce140f && !plugs.hostDrive) t.addRow({"(nothing plugged in)"});
    if (plugs.printer) t.addRow({"CE-126P", "printer"});
    if (plugs.ce140f)
        for (int d = 0; d < 2; ++d) {
            const Port11Plugs::Disk& disk = plugs.disks[static_cast<std::size_t>(d)];
            const std::string state = disk.in ? fmt("disk in, side %d", disk.side + 1) : std::string("no disk");
            t.addRow({d == 0 ? "CE-140F X:" : "CE-140F Y:", "floppy", disk.in ? "62 464 B" : "", "",
                      d == 1 && plugs.hostDrive ? state + "; Y: is the host drive" : state});
        }
    if (plugs.hostDrive)
        t.addRow({plugs.ce140f ? "Host drive Y:" : "Host drive", "disk", "", "",
                  plugs.folder.empty() ? "no folder" : plugs.folder});
    return t.render();
}

// ── SC61860 View ─────────────────────────────────────────────────────────

std::vector<std::string> Inspector1403::sc61860() const {
    const bool big = base_ == 0x8000;
    const std::uint8_t ext = board_.extLatch(), strobes = board_.keyStrobes();
    TextTable t({"Space", "Answers", "Now"});
    t.addRow({"0000–1FFF", "CPU ROM", ""});
    t.addRow({"2000–2FFF", "open bus", ""});
    t.addRow({"3000–31FF", "display RAM", "3000–30BF, again at 3100"});
    t.addRow({"3200–39FF", "open bus", ""});
    t.addRow({"3A00–3BFF", "EXT latch",
              fmt("%X: %s", ext & 0x0F, bits(ext, {{0, "EXT1"}, {1, "EXT2"}, {2, "EXT3"}, {3, "EXT4"}}).c_str())});
    t.addRow({"3C00–3DFF", "bank latch", latchText(board_.peek(0x3C00))});
    t.addRow({"3E00–3FFF", "key strobes",
              fmt("%02X: %s", strobes,
                  bits(strobes, {{0, "KO1"}, {1, "KO2"}, {2, "KO3"}, {3, "KO4"}, {4, "KO5"}, {5, "KO6"}, {6, "KO7"},
                                 {7, "OUT5"}})
                      .c_str())});
    t.addRow({"4000–7FFF", fmt("ROM bank %02X", board_.bankLatch()), "the latched bank"});
    if (big) {
        t.addRow({"8000–FFFF", "RAM (32K)", ""});
    } else {
        t.addRow({"8000–DFFF", "RAM again", "images of E000–FFFF"});
        t.addRow({"E000–FFFF", "RAM (8K)", ""});
    }
    std::vector<std::string> out = t.render();

    // The far call's bank stack: frames of the old 3C00 value and the
    // caller's return address, low byte first (as POPped off the CPU stack).
    out.push_back("");
    const std::uint16_t top = word(kBankStack);
    const int depth = (top - int(kBankFrames - 1)) / 3;
    if (top < kBankFrames - 1 || (top - (kBankFrames - 1)) % 3 != 0 || depth > kBankFramesFit + 2) {
        out.push_back(fmt("Bank stack: FF72 = %04X, not a frame boundary", top));
    } else {
        TextTable s({"Frame", "At", "Caller's bank", "Returns to"});
        for (int n = depth; n >= 1; --n) {
            const std::uint32_t at = kBankFrames + 3u * unsigned(n - 1);
            const std::uint8_t latch = peek(at);
            const std::uint16_t ret = word(at + 1);
            s.addRow({fmt("%d", n), fmt("%04X", unsigned(at)), latchText(latch),
                      ret >= 0x4000 && ret < 0x8000 ? fmt("%04X in bank %02X", ret, latch & 0x0F) : fmt("%04X", ret)});
        }
        if (!s.empty()) {
            std::vector<std::string> st = s.render();
            out.insert(out.end(), st.begin(), st.end());
        }
        addNote(out, fmt("Bank stack depth %d of %d (FF72 = %04X); the last far call's target: bank %02X (FF8F).", depth,
                         kBankFramesFit, top, peek(0xFF8F) & 0x0F));
    }
    return out;
}

// ── BASIC Area ───────────────────────────────────────────────────────────

std::vector<std::string> Inspector1403::basicArea() const {
    TextTable t({"Address", "Size", "Holds"}, {R::Left, R::Right, R::Left});
    auto row = [&](std::uint32_t lo, std::uint32_t hi, const std::string& what) {
        if (hi >= lo) t.addRow({range(lo, hi), sizeLabel(hi - lo + 1), what});
    };
    const std::uint32_t basicStart = base_ + kBasicOffset;
    row(base_, basicStart - 1, "small system RAM");
    const bool valid = pointersValid();
    if (valid) {
        const std::uint32_t start = word(kStart), end = word(kEnd), vars = word(kVariables), merge = word(kMerge);
        row(basicStart, start - 1, "machine-code reserve");
        if ((peek(0xFF12) & 0x80) && merge > start && merge <= end) {
            row(start, merge - 1, "program (FF01 …)");
            row(merge, end, "merged blocks, the last from FF05 (… FF03)");
        } else {
            row(start, end, "program (FF01 … FF03)");
        }
        row(end + 1, vars - 1, "free");
        row(vars, kFixed - 1, "arrays and two-letter variables (FF07 …)");
    } else {
        row(basicStart, kFixed - 1, "program and variables (the pointers are not set)");
    }
    row(kFixed, kLargeSystem - 1, "fixed variables Z … A");
    row(kLargeSystem, 0xFFFF, "large system RAM");
    std::vector<std::string> out = t.render();
    if (valid)
        addNote(out, fmt("RAM base %04X; MEM %d bytes free.", unsigned(base_), int(word(kVariables)) - int(word(kEnd)) - 1));
    else
        addNote(out, fmt("RAM base %04X.", unsigned(base_)));
    return out;
}

// ── Dumps ────────────────────────────────────────────────────────────────

std::vector<std::string> Inspector1403::dump(const std::string& title, std::uint32_t lo, std::uint32_t hi) const {
    std::vector<std::uint8_t> bytes;
    bytes.reserve(hi - lo + 1);
    for (std::uint32_t a = lo; a <= hi; ++a) bytes.push_back(peek(a));
    std::vector<std::string> out = calcu::formats::hexDump(bytes, lo);
    out.insert(out.begin(), "── " + title + " " + range(lo, hi) + " ──");
    return out;
}

} // namespace c1403
