#include "Loader1403.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>

#include "Program/ProgramFile.hpp"
#include "Program/ProgramLoader.hpp"
#include "Program/ProgramMemory.hpp"
#include "opening/Classify.hpp"
#include "sessions/Args.hpp"
#include "sessions/LibraryTopics.hpp"
#include "typing/Awaitable.hpp"

namespace c1403 {

using calcu::opening::CodeChoice;
using calcu::opening::ProgramBytes;
using calcu::opening::ProgramClass;
using calcu::opening::ProgramForm;
using calcu::opening::ProgramKind;
using calcu::sessions::Value;

namespace {

constexpr const char* kNoProgramMemory = "This machine takes no program.";

// The status segment that shows PRO, and with it the mode (PC-1403-Ref
// PC-140x/PC-140x-Display.md: 303D bit 4; setting it switches the mode).
constexpr std::uint16_t kModeSegments = 0x303D;
constexpr std::uint8_t kProBit = 0x10;
// An input line takes 79 keystrokes; the 80th is refused (PC-1403-Ref
// PC-140x/PC-140x-BASIC.md, limits).
constexpr std::size_t kMaxTypedLineLength = 79;

std::string hex(std::uint32_t a) {
    char b[8];
    std::snprintf(b, sizeof b, "&%04X", static_cast<unsigned>(a));
    return b;
}

bool named(std::string_view lowerName, std::initializer_list<std::string_view> suffixes) {
    return std::any_of(suffixes.begin(), suffixes.end(),
                       [&](std::string_view s) { return calcu::opening::endsWith(lowerName, s); });
}

bool tapeCode(const ProgramBytes& bytes) {
    return program::read(bytes, program::Wanted::Code).kind == program::Kind::TapeCode;
}

const char* kindName(program::Kind k) {
    switch (k) {
        case program::Kind::Empty: return "empty";
        case program::Kind::Listing: return "basic-listing";
        case program::Kind::TapeBasic: return "tape-basic";
        case program::Kind::TapeCode: return "tape-code";
        case program::Kind::Headerless: return "headerless";
        case program::Kind::Other: return "other";
    }
    return "other";
}

// A user-typed hex address: E030, &E030, $E030, 0xE030 (blanks around it
// ignored), at most &FFFF.
std::optional<std::uint32_t> hexAddress(std::string_view text) {
    std::size_t i = 0, n = text.size();
    while (i < n && std::isspace(static_cast<unsigned char>(text[i]))) i++;
    while (n > i && std::isspace(static_cast<unsigned char>(text[n - 1]))) n--;
    if (i < n && (text[i] == '&' || text[i] == '$')) i++;
    else if (n - i >= 2 && text[i] == '0' && (text[i + 1] == 'x' || text[i + 1] == 'X')) i += 2;
    if (i == n || n - i > 6) return std::nullopt;
    std::uint32_t v = 0;
    for (; i < n; i++) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (!std::isxdigit(c)) return std::nullopt;
        v = v * 16 + static_cast<std::uint32_t>(std::isdigit(c) ? c - '0' : std::toupper(c) - 'A' + 10);
    }
    if (v > 0xFFFF) return std::nullopt;
    return v;
}

// Where the code goes: the choice's address, a CSAVE M image's own, or none.
struct Placement {
    program::ProgramFile file;
    std::optional<std::uint16_t> address;
};

Placement placementOf(const ProgramBytes& image, const CodeChoice& c) {
    Placement p{program::read(image, program::Wanted::Code), std::nullopt};
    if (c.address) p.address = static_cast<std::uint16_t>(*c.address);
    else if (p.file.kind == program::Kind::TapeCode) p.address = p.file.startAddress;
    return p;
}

std::vector<std::string> linesOf(const std::string& listing) {
    std::vector<std::string> out;
    std::istringstream in(listing);
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) out.push_back(line);   // an empty line is left out
    }
    return out;
}

// The program area as the ROM keeps it: from the start pointer to the end
// marker (empty when the pointers frame none).
std::vector<std::uint8_t> areaOf(const ProgramMemory& m) { return program::programArea(m); }

// Whether the area holds `record` (a line as the ROM stores it) at a line's start.
bool holdsLine(const std::vector<std::uint8_t>& area, const std::vector<std::uint8_t>& record) {
    if (record.empty()) return false;
    std::size_t at = !area.empty() && area[0] == 0xFF ? 1 : 0;
    while (at + 3 <= area.size() && area[at] != 0xFF) {
        const std::size_t end = at + 3 + area[at + 2];
        if (end > area.size()) return false;
        if (end - at == record.size() && std::equal(record.begin(), record.end(), area.begin() + static_cast<std::ptrdiff_t>(at)))
            return true;
        at = end;
    }
    return false;
}

} // namespace

ProgramKind Loader1403::kindOf(const ProgramBytes& bytes, std::string_view name) const {
    const std::string n = calcu::opening::lowerAscii(name);
    if (!named(n, {".bas", ".tap", ".img", ".bin"})) return ProgramKind::None;
    return calcu::opening::endsWith(n, ".bin") || tapeCode(bytes) ? ProgramKind::MachineCode : ProgramKind::Basic;
}

calcu::opening::ProgramKindReply Loader1403::describe(const ProgramBytes& bytes, std::string_view name) const {
    const ProgramKind k = kindOf(bytes, name);
    const program::Wanted wanted =
        k == ProgramKind::MachineCode || tapeCode(bytes) ? program::Wanted::Code : program::Wanted::Basic;
    const program::ProgramFile f = program::read(bytes, wanted);
    calcu::opening::ProgramKindReply r;
    r.program = std::string(calcu::opening::programKindName(k));
    r.kind = kindName(f.kind);
    if (f.kind == program::Kind::Other) r.words = program::holds(f.token);
    r.damaged = f.refusal.find("damaged") != std::string::npos;
    if (f.kind == program::Kind::TapeBasic || f.kind == program::Kind::TapeCode) {
        r.hasHeader = true;
        r.headerName = f.name;
        if (f.kind == program::Kind::TapeCode) r.loadAddress = f.startAddress;
        r.length = f.payload.size();
    }
    return r;
}

std::variant<ProgramBytes, std::string> Loader1403::image(const ProgramBytes& bytes, int file) const {
    if (file > 1) return std::string("The file holds one program.");
    return bytes;
}

ProgramClass Loader1403::classify(const ProgramBytes& bytes) const {
    const program::ProgramFile basic = program::read(bytes, program::Wanted::Basic);
    switch (basic.kind) {
        case program::Kind::Empty: return {ProgramForm::Empty, {}};
        case program::Kind::Listing: return {ProgramForm::Listing, {}};
        case program::Kind::TapeBasic: return {ProgramForm::Tokenized, {}};
        case program::Kind::TapeCode: return {ProgramForm::Code, {}};
        // Program lines (an .img) when they are well formed, else code.
        case program::Kind::Headerless:
            return {basic.refusal.empty() ? ProgramForm::Tokenized : ProgramForm::Code, {}};
        // Plain text is typed in on request (a line without a number is
        // typed, and then not stored).
        case program::Kind::Other:
            return {basic.token == "text" ? ProgramForm::Text : ProgramForm::Other, program::holds(basic.token)};
    }
    return {ProgramForm::Other, {}};
}

std::string Loader1403::loadBasic(calcu::machine::Machine& m, const ProgramBytes& image, calcu::applog::AppLog&) {
    ProgramMemory* memory = calcu::machine::first<ProgramMemory>(m);
    if (!memory) return kNoProgramMemory;
    const program::Loaded l = program::loadFile(*memory, image, program::Wanted::Basic);
    return l.ok ? std::string() : l.refusal;
}

calcu::sessions::Task<calcu::opening::TypedIn> Loader1403::typeIn(calcu::sessions::OperationContext& ctx,
                                                                   calcu::typing::TypingEngine& engine,
                                                                   calcu::machine::Machine& m, std::string listing) {
    calcu::opening::TypedIn result;
    ProgramMemory* memory = calcu::machine::first<ProgramMemory>(m);
    const calcu::typing::TypingProfile* profile = engine.profile();
    if (!memory || !profile || !profile->charKeys) {
        result.error = calcu::sessions::kNoMachine;
        co_return result;
    }
    const std::vector<std::string> lines = linesOf(listing);
    // Every character of the listing has a key, or nothing is typed.
    for (const std::string& line : lines)
        for (char32_t c : calcu::typing::decodeUtf8(line))
            if (!profile->charKeys(c, nullptr)) {
                const std::string shown = c < 0x20 || c == 0x7F ? "U+" + std::to_string(static_cast<std::uint32_t>(c))
                                                                 : calcu::typing::encodeUtf8(c);
                result.error = "No key types the character \"" + shown + "\".";
                co_return result;
            }
    // Program lines are typed in PRO mode; the loader never switches the mode.
    if ((memory->peek(kModeSegments) & kProBit) == 0) {
        result.error = "The machine is not in PRO mode, where program lines are typed (the BASIC key switches to it).";
        co_return result;
    }

    const calcu::machine::TickRate rate = m.descriptor().tickRate;
    const calcu::machine::Ticks frame = calcu::sessions::OperationContext::runPiece(rate);
    const calcu::machine::Ticks stableBound = static_cast<calcu::machine::Ticks>(rate) * 6;
    for (const std::string& line : lines) {
        if (calcu::typing::decodeUtf8(line).size() > kMaxTypedLineLength) {
            result.rejectedLines.push_back(line);   // not typed: the editor takes no more keys
            continue;
        }
        const std::vector<std::uint8_t> before = areaOf(*memory);
        const calcu::typing::TypeResult t = co_await calcu::typing::typeTextAndWait(ctx, engine, line, /*enter=*/true);
        if (!t.done) {
            result.error = t.reason;
            co_return result;
        }
        // The program area still for 30 frames, at most 6 s.
        std::vector<std::uint8_t> last = areaOf(*memory);
        int still = 0;
        for (calcu::machine::Ticks spent = 0; still < 30 && spent < stableBound;) {
            spent += co_await ctx.run(frame);
            std::vector<std::uint8_t> now = areaOf(*memory);
            if (now == last) still++;
            else {
                still = 0;
                last = std::move(now);
            }
        }
        // Stored: the area changed, or it holds the line as the ROM stores
        // it (a line typed again as it was).
        const program::ProgramFile record = program::read(ProgramBytes(line.begin(), line.end()), program::Wanted::Basic);
        if (last == before && !(record.refusal.empty() && holdsLine(last, record.payload))) {
            result.rejectedLines.push_back(line);
            // The ERROR it shows is cleared with CL (C·CE; PC-1403-Ref
            // PC-140x/PC-140x-BASIC.md, error messages), so that the next
            // line is typed at the prompt.
            const calcu::typing::TypeResult cleared =
                co_await calcu::typing::typeAndWait(ctx, engine, {calcu::typing::Press{calcu::machine::KeyId{"cce"}}});
            if (!cleared.done) {
                result.error = cleared.reason;
                co_return result;
            }
        }
    }
    result.ok = result.rejectedLines.empty();
    if (!result.ok)
        result.error = std::to_string(result.rejectedLines.size()) + " program line(s) not stored (too long, or rejected by the editor)";
    co_return result;
}

std::variant<CodeChoice, std::string> Loader1403::codeChoice(const Value& a) const {
    CodeChoice c;
    const std::string text = calcu::sessions::textArg(a, "address");
    if (text.find_first_not_of(" \t") != std::string::npos) {
        const std::optional<std::uint32_t> addr = hexAddress(text);
        if (!addr) return std::string("Not a hex address (&0000-&FFFF).");
        c.address = *addr;
    }
    return c;
}

calcu::opening::CodePlanReply Loader1403::planCode(calcu::machine::Machine& m, const ProgramBytes& image,
                                                   const CodeChoice& choice) {
    calcu::opening::CodePlanReply r;
    r.placeholder = "hex, e.g. &E030";
    const Placement p = placementOf(image, choice);
    if (!p.file.refusal.empty()) {
        r.refusal = p.file.refusal;
        return r;
    }
    r.length = p.file.payload.size();
    if (p.file.kind == program::Kind::TapeCode) r.proposed = hex(p.file.startAddress);
    if (!p.address) {
        r.needsAddress = true;
        return r;
    }
    const ProgramMemory* memory = calcu::machine::first<ProgramMemory>(m);
    if (!memory) {
        r.refusal = kNoProgramMemory;
        return r;
    }
    r.refusal = program::codeRefusal(*memory, *p.address, p.file.payload.size());
    if (r.refusal.empty())
        r.where = "Goes to " + hex(*p.address) + "-" + hex(*p.address + static_cast<std::uint32_t>(r.length) - 1) + ".";
    return r;
}

std::variant<calcu::opening::CodeLoaded, std::string> Loader1403::loadCode(calcu::machine::Machine& m,
                                                                           const ProgramBytes& image,
                                                                           const CodeChoice& choice) {
    ProgramMemory* memory = calcu::machine::first<ProgramMemory>(m);
    if (!memory) return std::string(kNoProgramMemory);
    const std::optional<std::uint16_t> address =
        choice.address ? std::optional<std::uint16_t>(static_cast<std::uint16_t>(*choice.address)) : std::nullopt;
    const program::Loaded l = program::loadFile(*memory, image, program::Wanted::Code, address);
    if (!l.ok) return l.refusal;
    calcu::opening::CodeLoaded out;
    out.reply.range = hex(l.start) + "-" + hex(l.end);
    out.reply.summary = "Loaded " + std::to_string(l.end - l.start + 1u) + " bytes at " + hex(l.start) + "–" + hex(l.end);
    const program::CodeAdvice advice = program::codeAdvice(*memory, l.start, l.end);
    out.reply.newCommand = advice.newCommand;
    out.reply.newNote = advice.newNote;
    out.reply.callCommand = advice.callCommand;
    out.reply.callNote = advice.callNote;
    return out;
}

std::optional<std::vector<std::string>> listProgram(calcu::machine::Machine& m, std::string* error) {
    const ProgramMemory* memory = calcu::machine::first<ProgramMemory>(m);
    if (!memory) {
        if (error) *error = "This machine has no BASIC program.";
        return std::nullopt;
    }
    const std::vector<std::uint8_t> area = program::programArea(*memory);
    if (area.empty()) {
        if (error) *error = "The BASIC pointers frame no program area.";
        return std::nullopt;
    }
    program::Listing l = program::listing(area);
    if (!l.ok) {
        if (error) *error = l.error;
        return std::nullopt;
    }
    return std::move(l.lines);
}

} // namespace c1403
