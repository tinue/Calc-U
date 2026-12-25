#include "Debug/Inspect/Inspector1403.hpp"

#include <initializer_list>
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

// The system RAM (PC-140x-System-RAM.md, PC-1403 / PC-1403H).
constexpr std::uint32_t kFixed = 0xFB10;      // fixed variables Z…A, FB10–FBDF, whatever the RAM size
constexpr std::uint32_t kLargeSystem = 0xFBE0;
constexpr std::uint32_t kBankStack = 0xFF72;  // the far call's bank stack: pointer to its last byte
constexpr std::uint32_t kBankFrames = 0xFF74; // 3-byte frames from here up, FF73 = empty
constexpr int kBankFramesFit = 7;             // FF74–FF88; nothing checks the depth
constexpr double kWaitTick = 16.95;           // ms per unit of WAIT n (FF47)
constexpr std::uint8_t kGosubEmpty = 0xAC;    // FF36 with no GOSUB level

// ── Decoders of the Pointers view ───────────────────────────────────────

// The names of the set bits of `v`, "—" for none; comma-separated, as the
// names have several words.
std::string bits(std::uint8_t v, std::initializer_list<std::pair<int, const char*>> names) {
    return calcu::formats::bits(v, names, ", ");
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
// The PC-1460's (PC-1403-Ref PC-14x5-1475/PC-1460-ROM.md, Banks).
constexpr const char* kBankContents1460[4] = {"BASIC interpreter", "character generator, LCD output, plotter",
                                              "cold start, tape, serial port", "matrix mode"};

} // namespace

Inspector1403::Inspector1403(const Board& board, const char* cpu, std::uint16_t ramStart, const SystemRam& sys,
                             std::function<Port11Plugs()> plugs)
    : Sc61860Inspector(board, ramStart, sys,
                       Layout{kFixed, kLargeSystem, 0xFFFF, 0x3000, "Large System RAM", "large system RAM"},
                       std::move(plugs)),
      board1403_(board), cpu_(cpu) {}

// FF12 b7: the program holds merged blocks.
bool Inspector1403::merged() const { return (peek(0xFF12) & 0x80) != 0; }

// ── Pointers ─────────────────────────────────────────────────────────────

std::vector<std::string> Inspector1403::pointers() const {
    TextTable t({"Name", "Addr", "Value", "Meaning"});
    auto iram = [&](const char* name, std::uint8_t a, std::string (*d)(std::uint8_t)) {
        const std::uint8_t v = board_.cpu().ram(a);
        t.addRow({name, fmt("(%02X)", a), fmt("%02X", v), d(v)});
    };
    const Port11Plugs plugs = plugs_();

    t.addSpan("Program");
    pointer(t, "Start", sys_.basicStart, "BASIC start: the FF start marker");
    pointer(t, "End", sys_.basicEnd, "BASIC end: the FF end marker");
    pointer(t, "MERGE", sys_.mergeStart, "start of the last merged block");
    pointer(t, "Block", 0xFF98, "start of the merged block in use");
    pointer(t, "Statement", 0xFF58, "end of the last finished statement (ERROR, BREAK, ↑/↓)");
    pointer(t, "Halted at", 0xFF65, "where CONT and ↓ continue a halted program");
    pointer(t, "DATA", 0xFF2C, "RESTORE/READ pointer");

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
    pointer(t, "Variables", sys_.variables, "newest array or two-letter variable; FB10: none");
    pointer(t, "Top", 0xFF1C, "top of the variable area");
    pointer(t, "LET", 0xFF2E, "last variable assigned, address − 1");
    byte(t, "Kind", 0xFF30, "", decodeVariableKind);
    pointer(t, "INPUT", 0xFF31, "last variable read by INPUT or AREAD, address − 1");
    byte(t, "FOR", 0xFF35, "", forLevel);
    byte(t, "GOSUB", 0xFF36, "", [](std::uint8_t v) { return gosubLevel(v, kGosubEmpty); });
    byte(t, "Values", 0xFF37, "evaluator value stack, page FD (C0 empty)");
    byte(t, "Operators", 0xFF38, "evaluator operator stack, page 30 (40 empty)");

    t.addSpan("Mode and system");
    byte(t, "Mode", 0xFF16, "", decodeMode);
    byte(t, "Output", 0xFF12, "", decodeFf12);
    byte(t, "Flags", 0xFF13, "", decodeFf13);
    {
        const std::uint16_t n = word(0xFF47);
        t.addRow({"WAIT", "FF47", fmt("%04X", n), fmt("PRINT pauses %u × 16.95 ms = %.0f ms", n, n * kWaitTick)});
    }
    byte(t, "Password", sys_.passwordFlags, "", password);
    byte(t, "Keys", 0xFF8B, "", decodeFf8b);
    byte(t, "Key flags", 0xFF54, "", decodeKeyFlags);
    byte(t, "Input line", 0xFF55, "", decodeInputLine);
    byte(t, "RAM size", 0xFF1F, "", decodeRamSize);
    byte(t, "System", 0xFF00, "", decodeFf00);

    t.addSpan("Power-on");
    byte(t, "Variable area", 0xFF11, "", decodeFf11);
    byte(t, "Check flags", 0xFF15, "10 after ALL RESET; b5–b7: the prompt");
    byte(t, "Off marker", ramStart() + 0x24, "copy of FF1E: A5 or 5A after an orderly power-off");
    {
        std::string sig;
        bool intact = true, packed = true;
        for (std::uint32_t i = 0; i < 6; ++i) {
            const std::uint8_t b = peek(ramStart() + i);
            sig += fmt(i ? " %02X" : "%02X", b);
            intact = intact && b == 0x20 + i;
            packed = packed && b == 0x10 + i;
        }
        t.addRow({"Signature", fmt("%04X", unsigned(ramStart())), sig,
                  intact ? "intact" : packed ? "a packed image" : "missing: MEMORY ALL CLEAR O.K.? at power-on"});
    }

    if (plugs.printer || plugs.ce140f || plugs.hostDrive) {
        t.addSpan("11-pin port");
        byte(t, "Devices", 0xFF57, "", decodeFf57);
        byte(t, "Scratch", 0xFF94, "flags of the 11-pin and CE-140F code");
        if (plugs.ce140f || plugs.hostDrive) {
            byte(t, "File", 0xFF96, "file number of the current PRINT# / INPUT#");
            byte(t, "FILES", 0xFF97, "drive of the last FILES", decodeDriveLetter);
        }
    }

    computed(t);
    return t.render();
}

// Where the RAM shows again below itself.
std::string Inspector1403::images() const {
    const std::uint32_t size = 0x10000 - ramStart();
    if (size >= 0x8000) return "";
    if (size == 0x4000) return "again at 8000";
    if (size == 0x2000) return "again at 8000, A000 and C000";
    return fmt("again every %s from 8000", sizeLabel(size).c_str());
}

// ── Inventory ────────────────────────────────────────────────────────────

std::vector<std::string> Inspector1403::inventory() const {
    const std::uint8_t first = board1403_.firstBankLatch();
    const bool card = hasCardSlot();
    TextTable t({"Memory", "Kind", "Size", "Seen at", "Holds"}, {R::Left, R::Left, R::Right, R::Left, R::Left});
    t.addSpan("Built in");
    t.addRow({"CPU ROM", "ROM", "8K", "0000–1FFF", fmt("the %s's mask ROM", cpu_)});
    for (std::uint8_t b = 0; b < 4; ++b)
        t.addRow({fmt("ROM bank %02X", first + b), "ROM", "16K", "4000–7FFF",
                  fmt("%s; 7FFE–7FFF = %02X %02X", (card ? kBankContents1460 : kBankContents)[b], board1403_.peek(0x7FFE, b), board1403_.peek(0x7FFF, b))});
    if (!card) t.addRow({"RAM", "RAM", sizeLabel(0x10000 - ramStart()), range(ramStart(), 0xFFFF), images()});
    t.addRow({"Display RAM", "RAM", "192 B", "3000–30BF", "LCD, status, ROM scratch; again at 3100"});
    t.addRow({"Internal RAM", "RAM", "96 B", "(00–5F)", "the SC61860's registers and work area"});
    t.addRow({"Gate array", "I/O", "", "3A00–3FFF", "EXT latch, bank latch, key strobes"});

    if (card) {
        t.addSpan("Module slot");
        if (ramThere()) t.addRow({"RAM card", "RAM", sizeLabel(0x10000 - ramStart()), range(ramStart(), 0xFFFF), images()});
        else t.addRow({"(empty)"});
    }

    t.addSpan("11-pin port");
    const Port11Plugs plugs = plugs_();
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
    const std::uint8_t ext = board1403_.reg(BoardSpec::Register::DataLines), strobes = board1403_.reg(BoardSpec::Register::Strobe);
    TextTable t({"Space", "Answers", "Now"});
    t.addRow({"0000–1FFF", "CPU ROM", ""});
    t.addRow({"2000–2FFF", "open bus", ""});
    t.addRow({"3000–31FF", "display RAM", "3000–30BF, again at 3100"});
    t.addRow({"3200–39FF", "open bus", ""});
    t.addRow({"3A00–3BFF", "EXT latch",
              fmt("%X: %s", ext & 0x0F, bits(ext, {{0, "EXT1"}, {1, "EXT2"}, {2, "EXT3"}, {3, "EXT4"}}).c_str())});
    t.addRow({"3C00–3DFF", "bank latch", latchText(board1403_.peek(0x3C00))});
    t.addRow({"3E00–3FFF", "key strobes",
              fmt("%02X: %s", strobes,
                  bits(strobes, {{0, "KO1"}, {1, "KO2"}, {2, "KO3"}, {3, "KO4"}, {4, "KO5"}, {5, "KO6"}, {6, "KO7"},
                                 {7, "OUT5"}})
                      .c_str())});
    t.addRow({"4000–7FFF", fmt("ROM bank %02X", board1403_.bankLatch()), "the latched bank"});
    if (!ramThere()) {
        t.addRow({"8000–FFFF", "open bus", "no RAM card"});
        return t.render();
    }
    const std::uint32_t start = ramStart();
    if (start > 0x8000)
        t.addRow({range(0x8000, start - 1), fmt("%s again", ramName()), "images of " + range(start, 0xFFFF)});
    t.addRow({range(start, 0xFFFF), fmt("%s (%s)", ramName(), sizeLabel(0x10000 - start).c_str()), ""});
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

} // namespace c1403
