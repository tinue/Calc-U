#include "Loader1403.hpp"

#include <algorithm>

#include "Program/ProgramFile.hpp"
#include "Program/ProgramLoader.hpp"
#include "Program/ProgramMemory.hpp"
#include "opening/Classify.hpp"
#include "sessions/Args.hpp"
#include "sharpdx/SharpDx.hpp"

namespace c1403 {

using calcu::opening::CodeChoice;
using calcu::opening::ProgramBytes;
using calcu::opening::ProgramClass;
using calcu::opening::ProgramForm;
using calcu::opening::ProgramKind;
using calcu::sessions::Value;

namespace {

constexpr const char* kNoProgramMemory = "This machine takes no program.";
// A file on its own, before a machine takes it, is read with the PC-1403's
// BASIC.
constexpr const BasicDialect& kFileBasic = kPc1403Basic;

bool named(std::string_view lowerName, std::initializer_list<std::string_view> suffixes) {
    return std::any_of(suffixes.begin(), suffixes.end(),
                       [&](std::string_view s) { return calcu::opening::endsWith(lowerName, s); });
}

bool tapeCode(const ProgramBytes& bytes) {
    return program::read(bytes, program::Wanted::Code, kFileBasic).kind == program::Kind::TapeCode;
}

// By the name, and a CSAVE M image by its header.
ProgramKind kindByName(const std::string& lowerName, bool isTapeCode) {
    if (!named(lowerName, {".bas", ".tap", ".img", ".bin"})) return ProgramKind::None;
    return calcu::opening::endsWith(lowerName, ".bin") || isTapeCode ? ProgramKind::MachineCode : ProgramKind::Basic;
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

// Where the code goes: the choice's address, a CSAVE M image's own, or none.
struct Placement {
    program::ProgramFile file;
    std::optional<std::uint16_t> address;
};

std::optional<std::uint16_t> chosen(const CodeChoice& c) {
    return c.address ? std::optional<std::uint16_t>(static_cast<std::uint16_t>(*c.address)) : std::nullopt;
}

Placement placementOf(const ProgramBytes& image, const CodeChoice& c) {
    Placement p{program::read(image, program::Wanted::Code, kFileBasic), std::nullopt};
    p.address = program::codeAddress(p.file, chosen(c));
    return p;
}

} // namespace

ProgramKind Loader1403::kindOf(const ProgramBytes& bytes, std::string_view name) const {
    const std::string n = calcu::opening::lowerAscii(name);
    // Only a named BASIC file needs reading: is it a CSAVE M image?
    return kindByName(n, named(n, {".bas", ".tap", ".img"}) && tapeCode(bytes));
}

calcu::opening::ProgramKindReply Loader1403::describe(const ProgramBytes& bytes, std::string_view name) const {
    // One read as code tells a CSAVE M image; anything else but code is read again as BASIC.
    const program::ProgramFile code = program::read(bytes, program::Wanted::Code, kFileBasic);
    const bool isTapeCode = code.kind == program::Kind::TapeCode;
    const ProgramKind k = kindByName(calcu::opening::lowerAscii(name), isTapeCode);
    const program::ProgramFile f =
        k == ProgramKind::MachineCode || isTapeCode ? code : program::read(bytes, program::Wanted::Basic, kFileBasic);
    calcu::opening::ProgramKindReply r;
    r.program = std::string(calcu::opening::programKindName(k));
    r.kind = kindName(f.kind);
    if (f.kind == program::Kind::Other) r.words = sharpdx::words(f.token);
    r.damaged = f.damaged;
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
    const program::ProgramFile basic = program::read(bytes, program::Wanted::Basic, kFileBasic);
    switch (basic.kind) {
        case program::Kind::Empty: return {ProgramForm::Empty, {}};
        case program::Kind::Listing: return {ProgramForm::Listing, {}};
        case program::Kind::TapeBasic: return {ProgramForm::Tokenized, {}};
        case program::Kind::TapeCode: return {ProgramForm::Code, {}};
        // Program lines (an .img) when they are well formed, else code.
        case program::Kind::Headerless:
            return {basic.refusal.empty() ? ProgramForm::Tokenized : ProgramForm::Code, {}};
        case program::Kind::Other: return {ProgramForm::Other, sharpdx::words(basic.token)};
    }
    return {ProgramForm::Other, {}};
}

std::string Loader1403::loadBasic(calcu::machine::Machine& m, const ProgramBytes& image, calcu::applog::AppLog&) {
    ProgramMemory* memory = calcu::machine::first<ProgramMemory>(m);
    if (!memory) return kNoProgramMemory;
    const program::Loaded l = program::loadFile(*memory, image, program::Wanted::Basic);
    return l.ok ? std::string() : l.refusal;
}

std::variant<std::vector<std::string>, std::string> Loader1403::listBasic(calcu::machine::Machine& m) const {
    std::string why;
    auto lines = listProgram(m, &why);
    if (!lines) return why;
    return std::move(*lines);
}

std::variant<CodeChoice, std::string> Loader1403::codeChoice(const Value& a) const {
    CodeChoice c;
    if (std::string refusal = calcu::opening::addressArg(a, c); !refusal.empty()) return refusal;
    return c;
}

calcu::opening::CodePlanReply Loader1403::planCode(calcu::machine::Machine& m, const ProgramBytes& image,
                                                   const CodeChoice& choice) {
    calcu::opening::CodePlanReply r;
    const ProgramMemory* memory = calcu::machine::first<ProgramMemory>(m);
    if (!memory) {
        r.refusal = kNoProgramMemory;
        return r;
    }
    // The example: where BASIC starts on a fresh machine.
    r.placeholder = "hex, e.g. " + program::hex(memory->ramStart() + memory->systemRam().basicOffset);
    const Placement p = placementOf(image, choice);
    if (!p.file.refusal.empty()) {
        r.refusal = p.file.refusal;
        return r;
    }
    r.length = p.file.payload.size();
    if (p.file.kind == program::Kind::TapeCode) r.proposed = program::hex(p.file.startAddress);
    if (!p.address) {
        r.needsAddress = true;
        return r;
    }
    r.refusal = program::codeRefusal(*memory, *p.address, p.file.payload.size());
    if (r.refusal.empty())
        r.where = "Goes to " + program::hex(*p.address) + "-" + program::hex(*p.address + static_cast<std::uint32_t>(r.length) - 1) + ".";
    return r;
}

std::variant<calcu::opening::CodeLoaded, std::string> Loader1403::loadCode(calcu::machine::Machine& m,
                                                                           const ProgramBytes& image,
                                                                           const CodeChoice& choice) {
    ProgramMemory* memory = calcu::machine::first<ProgramMemory>(m);
    if (!memory) return std::string(kNoProgramMemory);
    const program::Loaded l = program::loadFile(*memory, image, program::Wanted::Code, chosen(choice));
    if (!l.ok) return l.refusal;
    calcu::opening::CodeLoaded out;
    out.reply.range = program::hex(l.start) + "-" + program::hex(l.end);
    out.reply.summary = "Loaded " + std::to_string(l.end - l.start + 1u) + " bytes at " + program::hex(l.start) + "–" + program::hex(l.end);
    const program::CodeAdvice advice = program::codeAdvice(*memory, l.start, l.end);
    out.reply.newCommand = advice.newCommand;
    out.reply.newNote = advice.newNote;
    out.reply.callCommand = advice.callCommand;
    out.reply.callNote = advice.callNote;
    // A PC-1403 file never names where to start: no command, only the guess.
    calcu::opening::noStartGiven(out.reply, program::hex(l.start));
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
    // MERGE leaves blocks, each ended by an FF where the next line would
    // start (a line number's high byte is never FF): every block's lines in
    // memory order.
    std::vector<std::string> out;
    auto block = [&](std::size_t from, std::size_t to) {
        if (to <= from) return true;
        using Diff = std::ptrdiff_t;
        sharpdx::Lines l = sharpdx::detokenize(
            memory->basic().device, std::vector<std::uint8_t>(area.begin() + static_cast<Diff>(from), area.begin() + static_cast<Diff>(to)));
        if (!l.ok && error) *error = l.error;
        out.insert(out.end(), l.lines.begin(), l.lines.end());
        return l.ok;
    };
    std::size_t from = 1, at = 1;
    while (at + 2 < area.size()) {
        if (area[at] == 0xFF) {
            if (!block(from, at)) return std::nullopt;
            from = ++at;
        } else {
            at += 3u + area[at + 2];   // number, length, the bytes
        }
    }
    if (!block(from, area.size())) return std::nullopt;   // the last block, its FF too
    return out;
}

std::optional<calcu::opening::Assembly> Loader1403::assemble(const std::string& path, std::string_view formats,
                                                          bool debug, const calcu::opening::SourceRead& read,
                                                          const calcu::opening::AssemblySettings& settings) const {
    return sharpdx::assembleForLoader(path, formats, debug, read, settings);
}

} // namespace c1403
