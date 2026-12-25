#include "Debug/Inspect/Sc61860Inspector.hpp"

#include <utility>

#include "formats/HexDump.hpp"
#include "formats/TextFormat.hpp"

namespace c1403 {

using calcu::debugger::InspectorEntry;
using calcu::debugger::InspectorGroup;
using calcu::formats::addNote;
using calcu::formats::fmt;
using calcu::formats::range;
using calcu::formats::sizeLabel;
using calcu::formats::TextTable;
using calcu::formats::titled;
using R = TextTable::Align;

namespace {

constexpr const char* kNoRam = "No RAM card in the slot.";

// The views by their short names, in bar order, and whether they show what
// the RAM holds; the small system RAM's only
// where the model has one.
struct ViewName {
    const char* name;
    const char* title;
    InspectorGroup group;
    bool ofRam = true;
};
constexpr ViewName kViews[] = {
    {"pointers", "Pointers", InspectorGroup::Pill},
    {"inventory", "Inventory", InspectorGroup::Memory, false},
    {"sc61860", "SC61860 View", InspectorGroup::Memory, false},
    {"basic", "BASIC Area", InspectorGroup::Memory},
    {"dump-basic", "BASIC Area", InspectorGroup::Dump},
    {"dump-program", "Program", InspectorGroup::Dump},
    {"dump-system", nullptr, InspectorGroup::Dump},   // the layout's systemTitle
    {"dump-small-system", "Small System RAM", InspectorGroup::Dump},
    {"dump-display", "Display RAM", InspectorGroup::Dump, false},
    {"dump-iram", "Internal RAM", InspectorGroup::Dump, false},
};

} // namespace

Sc61860Inspector::Sc61860Inspector(const Sc61860Board& board, std::uint16_t ramStart, const SystemRam& sys,
                                   Layout layout, std::function<Port11Plugs()> plugs)
    : board_(board), base_(ramStart), sys_(sys), layout_(layout), plugs_(std::move(plugs)) {}

bool Sc61860Inspector::pointersValid() const {
    const std::uint32_t start = word(sys_.basicStart), end = word(sys_.basicEnd), vars = word(sys_.variables);
    return start >= basicStart() && start < end && end < vars && vars <= variablesEnd();
}

std::vector<InspectorEntry> Sc61860Inspector::menu() const {
    std::vector<InspectorEntry> out;
    for (const ViewName& v : kViews) {
        const std::string name = v.name;
        if (name == "dump-small-system" && sys_.basicOffset == 0) continue;
        const char* title = name == "dump-small-system" ? layout_.smallTitle : v.title ? v.title : layout_.systemTitle;
        out.push_back({v.name, title, v.group,
                       (!v.ofRam || ramThere()) && (name != "dump-program" || pointersValid())});
    }
    return out;
}

std::optional<std::vector<std::string>> Sc61860Inspector::view(const std::string& n) const {
    if (!ramThere())
        for (const InspectorEntry& e : menu())
            if (e.name == n && !e.enabled) return titled(e.title, {kNoRam});
    if (n == "pointers") return titled("Pointers", pointers());
    if (n == "inventory") return titled("Inventory", inventory());
    if (n == "sc61860") return titled("SC61860 View", sc61860());
    if (n == "basic") return titled("BASIC Area", basicArea());
    if (n == "dump-basic") return dump("BASIC Area", basicStart(), variablesEnd() - 1);
    if (n == "dump-program") {
        if (!pointersValid()) return titled("Program", {"The BASIC pointers are not set."});
        return dump("Program", word(sys_.basicStart), word(sys_.basicEnd));
    }
    if (n == "dump-system") return dump(layout_.systemTitle, layout_.fixed, layout_.ramEnd);
    if (n == "dump-small-system" && sys_.basicOffset > 0) return dump(layout_.smallTitle, ramStart(), basicStart() - 1);
    if (n == "dump-display") {
        std::vector<std::string> out;
        for (int i = 0; i < layout_.displayDrivers; ++i) {
            const std::uint32_t at = layout_.displayRam + static_cast<std::uint32_t>(i) * layout_.displayStep;
            if (i > 0) out.push_back("");
            for (std::string& line : dump("Display RAM", at, at + 0xBF)) out.push_back(std::move(line));
        }
        return out;
    }
    if (n == "dump-iram")   // the SC61860's 96 bytes
        return titled("Internal RAM 00–5F", calcu::formats::hexDump(
                                                 0, 0x5F, [&](std::uint32_t a) { return board_.cpu().ram(std::uint8_t(a)); }, 2));
    return std::nullopt;
}

// ── Pointers ─────────────────────────────────────────────────────────────

void Sc61860Inspector::byte(TextTable& t, const char* name, std::uint32_t a, const char* note,
                            const Decode& decode) const {
    const std::uint8_t v = peek(a);
    std::string meaning = note;
    if (decode) {
        const std::string decoded = decode(v);
        if (!decoded.empty()) meaning = meaning.empty() ? decoded : meaning + ": " + decoded;
    }
    t.addRow({name, fmt("%04X", unsigned(a)), fmt("%02X", v), meaning});
}

void Sc61860Inspector::pointer(TextTable& t, const char* name, std::uint32_t a, const char* note) const {
    t.addRow({name, fmt("%04X", unsigned(a)), fmt("%04X", word(a)), note});
}

void Sc61860Inspector::computed(TextTable& t) const {
    t.addSpan("Computed");
    if (!pointersValid()) {
        t.addRow({"—", "", "", "The BASIC pointers are not set."});
        return;
    }
    const unsigned s = sys_.basicStart, e = sys_.basicEnd, v = sys_.variables;
    const int start = word(s), end = word(e), vars = word(v);
    t.addRow({"MEM", "", fmt("%d", vars - end - 1), fmt("%04X − %04X − 1", v, e)});
    t.addRow({"Program", "", fmt("%d", end - start + 1), fmt("%04X … %04X, both markers counted", s, e)});
    t.addRow({"Reserve", "", fmt("%d", start - int(basicStart())),
              fmt("machine-code reserve, %04X up to %04X", unsigned(basicStart()), s)});
    t.addRow({"Variables", "", fmt("%d", int(variablesEnd()) - vars), fmt("%04X − %04X", unsigned(variablesEnd()), v)});
}

std::string Sc61860Inspector::forLevel(std::uint8_t v) {
    if (v < 0x06 || v > 0x06 + 0x12 * 5 || (v - 0x06) % 0x12 != 0) return "not set";
    const int n = (v - 0x06) / 0x12;
    return fmt("%d open FOR loop%s of 5", n, n == 1 ? "" : "s");
}

int Sc61860Inspector::gosubDepth(std::uint8_t v, std::uint8_t empty) {
    if (v < empty || v > empty + 2 * kGosubLevels || (v - empty) % 2 != 0) return -1;
    return (v - empty) / 2;
}

std::string Sc61860Inspector::gosubLevel(std::uint8_t v, std::uint8_t empty) {
    const int n = gosubDepth(v, empty);
    return n < 0 ? std::string("not set") : fmt("%d GOSUB level%s of %d", n, n == 1 ? "" : "s", kGosubLevels);
}

std::string Sc61860Inspector::password(std::uint8_t v) {
    return v & SystemRam::kPasswordOn ? "protected" : "not protected";
}

std::string Sc61860Inspector::decodeAngle(std::uint8_t v) {
    switch (v & 0x07) {
    case 0x01: return "DEGREE";
    case 0x02: return "RADIAN";
    case 0x04: return "GRAD";
    default: return "not set";
    }
}

// ── Rows the models share ────────────────────────────────────────────────

void Sc61860Inspector::addPort11Printer(TextTable& t) const {
    t.addSpan("11-pin port");
    if (plugs_().printer) t.addRow({"CE-126P", "printer"});
    else t.addRow({"(nothing plugged in)"});
}

void Sc61860Inspector::addGosubStack(std::vector<std::string>& out, std::uint32_t levelAt, std::uint32_t stack,
                                     std::uint8_t empty) const {
    out.push_back("");
    const std::uint8_t level = peek(levelAt);
    const int depth = gosubDepth(level, empty);
    if (depth < 0) {
        out.push_back(fmt("GOSUB stack: %04X = %02X, not a level", unsigned(levelAt), level));
        return;
    }
    TextTable t({"Level", "At", "Returns to"});
    for (int n = depth; n >= 1; --n) {
        const std::uint32_t at = stack + 2u * unsigned(n - 1);
        t.addRow({fmt("%d", n), fmt("%04X", unsigned(at)), fmt("%04X", word(at))});
    }
    if (!t.empty())
        for (std::string& line : t.render()) out.push_back(std::move(line));
    addNote(out, fmt("GOSUB stack depth %d of %d (%04X = %02X).", depth, kGosubLevels, unsigned(levelAt), level));
}

// ── BASIC Area ───────────────────────────────────────────────────────────

std::vector<std::string> Sc61860Inspector::basicArea() const {
    TextTable t({"Address", "Size", "Holds"}, {R::Left, R::Right, R::Left});
    auto row = [&](std::uint32_t lo, std::uint32_t hi, const std::string& what) {
        if (hi >= lo) t.addRow({range(lo, hi), sizeLabel(hi - lo + 1), what});
    };
    const unsigned s = sys_.basicStart, e = sys_.basicEnd;
    if (sys_.basicOffset > 0) row(ramStart(), basicStart() - 1, layout_.smallHolds);
    const bool valid = pointersValid();
    if (valid) {
        const std::uint32_t start = word(s), end = word(e), vars = word(sys_.variables), merge = word(sys_.mergeStart);
        row(basicStart(), start - 1, "machine-code reserve");
        if (merged() && merge > start && merge <= end) {
            row(start, merge - 1, fmt("program (%04X …)", s));
            row(merge, end, fmt("merged blocks, the last from %04X (… %04X)", unsigned(sys_.mergeStart), e));
        } else {
            row(start, end, fmt("program (%04X … %04X)", s, e));
        }
        row(end + 1, vars - 1, "free");
        row(vars, variablesEnd() - 1, fmt("arrays and two-letter variables (%04X …)", unsigned(sys_.variables)));
    } else {
        row(basicStart(), variablesEnd() - 1, "program and variables (the pointers are not set)");
    }
    row(variablesEnd(), layout_.fixed - 1, "not used by BASIC");
    row(layout_.fixed, (layout_.work ? layout_.work : layout_.system) - 1, "fixed variables Z … A");
    if (layout_.work) row(layout_.work, layout_.system - 1, layout_.workHolds);
    row(layout_.system, layout_.ramEnd, layout_.systemHolds);
    std::vector<std::string> out = t.render();
    if (valid)
        addNote(out, fmt("RAM base %04X; MEM %d bytes free.", unsigned(ramStart()), int(word(sys_.variables)) - int(word(e)) - 1));
    else
        addNote(out, fmt("RAM base %04X.", unsigned(ramStart())));
    return out;
}

// ── Dumps ────────────────────────────────────────────────────────────────

std::vector<std::string> Sc61860Inspector::dump(const std::string& title, std::uint32_t lo, std::uint32_t hi) const {
    return titled(title + " " + range(lo, hi), calcu::formats::hexDump(lo, hi, [this](std::uint32_t a) { return peek(a); }));
}

} // namespace c1403
