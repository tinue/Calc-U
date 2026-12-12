#include "app/SharpProgramLoader.hpp"

#include <memory>

#include "Loaders.hpp"
#include "Machine/SharpProductKinds.hpp"
#include "ProgramFile.hpp"
#include "app/BasicListing.hpp"
#include "opening/Classify.hpp"
#include "sessions/Args.hpp"
#include "sharpdx/SharpDx.hpp"

namespace cu1600 {

using calcu::opening::CodeChoice;
using calcu::opening::ProgramBytes;
using calcu::opening::ProgramClass;
using calcu::opening::ProgramForm;
using calcu::opening::ProgramKind;
using calcu::sessions::Value;
using machinecode::hexAddress;

namespace {

const char* kindName(programfile::Kind k) {
    using programfile::Kind;
    switch (k) {
        case Kind::Empty: return "empty";
        case Kind::BasicListing: return "basic-listing";
        case Kind::BasicPC1500: return "basic-pc1500";
        case Kind::BasicPC1600: return "basic-pc1600";
        case Kind::CodeLH5801: return "code-lh5801";
        case Kind::CodeZ80: return "code-z80";
        case Kind::Headerless: return "headerless";
        case Kind::Other: return "other";
    }
    return "other";
}

// A file of a WAV goes to the code loader when it is code, to the BASIC
// loader otherwise (which says why it is none).
std::string_view tapeProgram(programfile::Kind k) {
    return calcu::opening::programKindName(programfile::isCode(k) ? ProgramKind::MachineCode : ProgramKind::Basic);
}

ProgramKind kindOfFile(const programfile::ProgramFile& f, std::string_view name) {
    using programfile::Kind;
    if (programfile::isBasic(f.kind)) return ProgramKind::Basic;
    if (programfile::isCode(f.kind)) return ProgramKind::MachineCode;
    switch (f.kind) {
        // The classifier's guess alone also takes JPEGs, PDFs and fonts for
        // code, hence the name; `.rom` is none.
        case Kind::Headerless:
            return f.looksLikeCode && calcu::opening::endsWith(calcu::opening::lowerAscii(name), ".bin")
                       ? ProgramKind::MachineCode
                       : ProgramKind::None;
        // A cassette WAV without a file that can be read goes to the BASIC
        // loader, which says why; other files go nowhere.
        case Kind::Other: return f.fromTape ? ProgramKind::Basic : ProgramKind::None;
        default: return ProgramKind::None;
    }
}

sharp::loaders::CodeRequest requestOf(const CodeChoice& c) {
    sharp::loaders::CodeRequest r;
    r.address = c.address;
    r.length = c.length;
    if (c.processor == "lh5803") r.cpu = machinecode::Cpu::LH5803;
    else if (c.processor == "z80") r.cpu = machinecode::Cpu::Z80;
    return r;
}

} // namespace

ProgramKind SharpProgramLoader::kindOf(const ProgramBytes& bytes, std::string_view name) const {
    return kindOfFile(programfile::classify(bytes), name);
}

// Load Program… of a headerless `.bin` is machine code, as the user says,
// whatever the classifier guesses; the code plan then says what it cannot
// load.
ProgramKind SharpProgramLoader::kindOfChosen(const ProgramBytes& bytes, std::string_view name) const {
    const programfile::ProgramFile f = programfile::classify(bytes);
    if (f.kind == programfile::Kind::Headerless && calcu::opening::endsWith(calcu::opening::lowerAscii(name), ".bin"))
        return ProgramKind::MachineCode;
    return kindOfFile(f, name);
}

calcu::opening::ProgramKindReply SharpProgramLoader::describe(const ProgramBytes& bytes, std::string_view name) const {
    const programfile::ProgramFile pf = programfile::classify(bytes);
    const sharp::loaders::FileKind k = sharp::loaders::fileKind(bytes, pf);
    calcu::opening::ProgramKindReply r;
    r.program = std::string(calcu::opening::programKindName(kindOfFile(pf, name)));
    r.kind = kindName(k.kind);
    r.words = k.words;
    if (k.looksLike) r.looksLike = *k.looksLike == machinecode::Cpu::Z80 ? "z80" : "lh5803";
    r.damaged = k.damaged;
    if (k.header) {
        r.hasHeader = true;
        r.headerName = k.header->name;
        r.loadAddress = k.header->loadAddress;
        r.bank = k.header->bank;
        r.length = k.header->length;
        r.start = k.header->start.value_or(0);
    }
    r.tapeFiles = k.tapeFiles;
    for (programfile::Kind t : k.tapeKinds) {
        r.tapeKinds.push_back(kindName(t));
        r.tapePrograms.push_back(std::string(tapeProgram(t)));
    }
    return r;
}

std::variant<ProgramBytes, std::string> SharpProgramLoader::image(const ProgramBytes& bytes, int file) const {
    std::string why;
    auto img = sharp::loaders::image(bytes, file, &why);
    if (!img) return why;
    return std::move(*img);
}

ProgramClass SharpProgramLoader::classify(const ProgramBytes& bytes) const {
    using programfile::Kind;
    const programfile::ProgramFile f = programfile::classify(bytes);
    if (f.kind == Kind::BasicListing) return {ProgramForm::Listing, {}};
    if (programfile::isBasic(f.kind)) return {ProgramForm::Tokenized, {}};
    if (programfile::isCode(f.kind) || f.kind == Kind::Headerless) return {ProgramForm::Code, {}};
    if (f.kind == Kind::Empty) return {ProgramForm::Empty, {}};
    return {ProgramForm::Other, sharpdx::words(f.token)};
}

std::string SharpProgramLoader::loadBasic(calcu::machine::Machine& m, const ProgramBytes& image,
                                          calcu::applog::AppLog& log) {
    const sharp::loaders::BasicLoaded r = sharp::loaders::loadBasic(m, image);
    for (const std::string& w : r.warnings) log.warn(w);
    for (const std::string& d : r.details) log.debug(d);
    return r.ok ? std::string() : r.refusal;
}

std::variant<std::vector<std::string>, std::string> SharpProgramLoader::listBasic(calcu::machine::Machine& m) const {
    const sharp::LoaderMemory* memory = calcu::machine::first<sharp::LoaderMemory>(m);
    if (!memory) return std::string("The machine has no BASIC memory.");
    BasicListingReply l = basicListing(*memory);
    if (!l.problem.empty()) return l.problem;
    return l.lines;
}

std::variant<CodeChoice, std::string> SharpProgramLoader::codeChoice(const Value& a) const {
    CodeChoice c;
    if (std::string refusal = calcu::opening::addressArg(a, c); !refusal.empty()) return refusal;
    if (a.find("length")) {
        const std::int64_t n = calcu::sessions::truncatedIntegerArg(a, "length", -1);
        if (n < 0) return std::string("The length is no number.");
        c.length = static_cast<std::size_t>(n);
    }
    const std::string cpu = calcu::sessions::textArg(a, "cpu");
    if (!cpu.empty()) {
        const std::string lower = calcu::opening::lowerAscii(cpu);
        if (lower != "lh5803" && lower != "z80") return "There is no processor \"" + cpu + "\" (lh5803, z80).";
        c.processor = lower;
    }
    return c;
}

calcu::opening::CodePlanReply SharpProgramLoader::planCode(calcu::machine::Machine& m, const ProgramBytes& image,
                                                           const CodeChoice& choice) {
    const sharp::loaders::CodePlan p = sharp::loaders::planCode(m, image, requestOf(choice));
    calcu::opening::CodePlanReply r;
    r.refusal = p.refusal;
    r.needsAddress = p.needsAddress();
    r.length = p.file.payload.size();
    const bool pc1600 = p.target == machinecode::Target::PC1600;
    if (r.needsAddress && p.plan.defaultAddr != 0) r.proposed = hexAddress(p.plan.defaultAddr);
    r.placeholder = !pc1600 ? "hex, e.g. &7C01"
                    : p.plan.cpu == machinecode::Cpu::LH5803 ? "hex, e.g. &40C5"
                                                             : "hex, e.g. &C0C5";
    if (pc1600) r.cpu = p.plan.cpu == machinecode::Cpu::LH5803 ? "LH5803" : "Z-80";
    r.cpuNote = sharp::loaders::cpuNote(p);
    r.where = sharp::loaders::where(p);
    return r;
}

std::variant<calcu::opening::CodeLoaded, std::string> SharpProgramLoader::loadCode(calcu::machine::Machine& m,
                                                                                   const ProgramBytes& image,
                                                                                   const CodeChoice& choice) {
    auto loaded = sharp::loaders::loadCode(m, image, requestOf(choice));
    if (auto* why = std::get_if<std::string>(&loaded)) return std::move(*why);
    const sharp::loaders::CodeLoaded& c = std::get<sharp::loaders::CodeLoaded>(loaded);
    calcu::opening::CodeLoaded out;
    out.reply.summary = c.summary;
    out.reply.range = c.range;
    out.reply.area = c.area;
    out.reply.bank = c.bank;
    out.reply.newCommand = c.advice.newCommand;
    out.reply.newNote = c.advice.newNote;
    out.reply.callCommand = c.advice.callCommand;
    out.reply.callNote = c.advice.callNote;
    out.reply.warnings = c.warnings;
    // Auto-run: code whose header names where to start is started by its
    // CALL; other code (no header, or a header start of 0 or &FFFF) gets
    // no command, only the guess at its first byte.
    if (c.headerStart) out.startCommand = c.advice.callCommand;
    else calcu::opening::noStartGiven(out.reply, hexAddress(c.address));
    return out;
}

std::optional<calcu::opening::Assembly> SharpProgramLoader::assemble(const std::string& path, std::string_view formats,
                                                          bool debug, const calcu::opening::SourceRead& read,
                                                          const calcu::opening::AssemblySettings& settings) const {
    return sharpdx::assembleForLoader(path, formats, debug, read, settings);
}

} // namespace cu1600
