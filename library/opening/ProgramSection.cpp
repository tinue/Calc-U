#include "opening/ProgramSection.hpp"

#include "applog/AppLog.hpp"
#include "files/Files.hpp"
#include "formats/Flow.hpp"
#include "machine/ProgramMachines.hpp"
#include "opening/AssemblySource.hpp"
#include "opening/ProgramPart.hpp"
#include "formats/Number.hpp"
#include "machine/Names.hpp"
#include "presets/Engine.hpp"
#include "presets/Reader.hpp"
#include "sessions/LibraryTopics.hpp"
#include "typing/Awaitable.hpp"
#include <algorithm>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <variant>
#include <vector>

namespace calcu::opening {

namespace {

using formats::YamlNode;
using presets::After;
using presets::Item;
using presets::ItemResult;
using presets::ReadContext;
using presets::RunContext;
using sessions::Task;

std::string text(const YamlNode& n) { return formats::scalarText(n); }

std::string lastPartOf(const std::string& path) {
    const std::size_t slash = path.find_last_of("/\\:");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

enum class ProgramWay { LoadBasic, Code };

class ProgramItem final : public Item {
public:
    ProgramItem(ProgramLoader& l, ProgramPart* s) : loader(l), shows(s) {}
    ProgramLoader& loader;
    ProgramPart* shows;
    ProgramWay way = ProgramWay::LoadBasic;
    ProgramBytes bytes;
    std::string name;     // the file as written; empty for text:
    CodeChoice choice;
    std::vector<std::string> usage;   // an assembly source's `.usage` lines
    std::vector<std::string> machines;   // an assembly source's `.machine` names

    Task<ItemResult> carryOut(RunContext& run) override {
        machine::Machine* m = run.machine();
        if (!m) co_return ItemResult{false, sessions::kNoMachine, {}};
        if (std::string why = machine::wrongMachine(lastPartOf(name), machines, m->descriptor()); !why.empty())
            co_return failed(std::move(why));
        switch (way) {
            case ProgramWay::LoadBasic: {
                const std::string refused = loader.loadBasic(*m, bytes, run.session().appLog());
                if (!refused.empty()) co_return failed(programRefusal(name, refused));
                co_return ItemResult{};
            }
            case ProgramWay::Code: {
                auto loaded = loader.loadCode(*m, bytes, choice);
                if (const auto* why = std::get_if<std::string>(&loaded)) co_return failed(programRefusal(name, *why));
                CodeLoaded& code = std::get<CodeLoaded>(loaded);
                run.progress("  program: " + code.reply.summary);
                if (shows) shows->showLoaded(lastPartOf(name), code, /*run=*/true, usage);
                if (code.startCommand.empty()) co_return ItemResult{};
                // Auto-run (preset.md §4.1): the starting command; the
                // implicit wait lets the code return.
                typing::TypingEngine* engine = run.typing();
                if (!engine) co_return failed("This product types no keys.");
                const std::string command = code.startCommand;
                const typing::TypeResult t = co_await typing::typeTextAndWait(
                    run.op(), *engine, command, true, {typing::Origin::Preset, run.firstPressAtOnce()});
                if (!t.done) co_return failed(t.reason);
                run.progress("  program: started with " + command);
                co_return ItemResult{};
            }
        }
        co_return ItemResult{};
    }
    After after() const override { return After::Idle; }
    bool needsRunningMachine() const override { return true; }
    std::string logText() const override {
        if (name.empty()) return "program: text";
        return "program: " + name;
    }

private:
    static ItemResult failed(std::string why) { return ItemResult{false, std::move(why), {}}; }
};

// An assembly source a preset names: its loadable file, its includes read
// as the preset reads the files it names. On disk the source is where it
// lies; in the bundle or without a folder cuasm sees it below "/", its
// path from the preset's folder, and the files it names are read from there
// again.
std::variant<AssembledProgram, std::string> assembledFor(ProgramLoader& loader, ReadContext& ctx,
                                                         const std::string& path, const ProgramBytes& source,
                                                         const AssemblySettings& settings) {
    const std::string onDisk = ctx.source().resolvedName(path);
    const bool absolute = files::toPath(onDisk).is_absolute();
    const std::string sourcePath =
        absolute ? sourcePathOf(path, onDisk)
                 : files::fromPath((std::filesystem::path("/") / files::toPath(path)).lexically_normal());
    const SourceRead read = [&ctx, absolute](const std::string& p) -> std::optional<ProgramBytes> {
        auto r = ctx.source().readNamed(absolute ? p : p.substr(1));
        if (auto* bytes = std::get_if<std::vector<std::uint8_t>>(&r)) return std::move(*bytes);
        return std::nullopt;
    };
    return assembleForLoading(loader, lastPartOf(path), sourcePath, source, read, settings, applog::nullAppLog());
}

bool isSymbolName(const std::string& s) {
    const auto letter = [](char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'; };
    if (s.empty() || !letter(s[0])) return false;
    return std::all_of(s.begin(), s.end(), [&](char c) { return letter(c) || (c >= '0' && c <= '9'); });
}

// `defines:` as cuasm's -D ("NAME=value", the value in decimal), or
// nullopt after its error.
std::optional<std::vector<std::string>> readDefines(const YamlNode& n, ReadContext& ctx, int line) {
    if (!n.isMap() || n.map.empty()) {
        ctx.error(line, "program: defines: is a block of NAME: number, for the source's NAME ?= ….");
        return std::nullopt;
    }
    std::vector<std::string> out;
    for (const auto& [name, v] : n.map) {
        const auto value = v.isScalar() ? formats::parseNumber(text(v)) : std::nullopt;
        if (!isSymbolName(name) || !value) {
            ctx.error(v.lineOr(line), "program: defines: " + name + ": is a symbol's name and a number.");
            return std::nullopt;
        }
        out.push_back(name + "=" + std::to_string(*value));
    }
    return out;
}

// A key given twice inside the block is refused.
bool twice(const YamlNode& block, ReadContext& ctx, int line) {
    std::set<std::string> seen;
    bool found = false;
    for (const auto& [k, v] : block.map)
        if (!seen.insert(k).second) {
            ctx.error(v.lineOr(line), "program: " + k + ": is given twice.");
            found = true;
        }
    return found;
}

std::unique_ptr<Item> readProgram(const YamlNode& n, ReadContext& ctx, ProgramLoader& loader, ProgramPart* shows) {
    const ProgramLoader::Capabilities can = loader.capabilities();
    const int at = n.line;
    if (!n.isMap() || n.map.empty()) {
        ctx.error(at, "program: is a block with file: or text:.");
        return nullptr;
    }
    if (twice(n, ctx, at)) return nullptr;
    std::vector<std::string> fields{"file", "text", "address"};
    if (can.takesLength) fields.push_back("length");
    // cuasm's -D, --machine, --mem…: for an assembly source only.
    const std::vector<std::string> asmFields{"defines", "machine", "mem", "mem1", "mem2"};
    fields.insert(fields.end(), asmFields.begin(), asmFields.end());
    bool ok = true;
    for (const auto& [k, v] : n.map)
        if (std::find(fields.begin(), fields.end(), k) == fields.end()) {
            ctx.error(v.lineOr(at), "program: has no field " + k + "; its fields are " + machine::listText(fields) + ".");
            ok = false;
        }
    if (!ok) return nullptr;
    const YamlNode* file = n.find("file");
    const YamlNode* textNode = n.find("text");
    const YamlNode* address = n.find("address");
    const YamlNode* length = n.find("length");
    const YamlNode* definesNode = n.find("defines");
    if (!file == !textNode) {
        ctx.error(at, "program: takes exactly one of file: and text:.");
        return nullptr;
    }
    auto item = std::make_unique<ProgramItem>(loader, shows);
    if (address) {
        const auto a = address->isScalar() ? formats::parseNumber(text(*address)) : std::nullopt;
        if (!a || *a < 0 || *a > 0xFFFF) {
            ctx.error(address->lineOr(at), "program: address: is a number from 0 to &FFFF.");
            return nullptr;
        }
        item->choice.address = static_cast<std::uint32_t>(*a);
    }
    if (length) {
        const auto l = length->isScalar() ? formats::parseNumber(text(*length)) : std::nullopt;
        if (!l || *l < 0) {
            ctx.error(length->lineOr(at), "program: length: is a number of bytes.");
            return nullptr;
        }
        item->choice.length = static_cast<std::size_t>(*l);
    }
    const std::string onlyCode = can.takesLength ? "program: address: and length: go with machine code; "
                                                 : "program: address: goes with machine code; ";
    const int definesLine = definesNode ? definesNode->lineOr(at) : at;
    AssemblySettings settings;
    // The first assembly field given, for the error when the file is no source.
    const YamlNode* asmNode = nullptr;
    std::string asmField;
    for (const std::string& f : asmFields)
        if (const YamlNode* v = n.find(f)) {
            if (!asmNode) asmNode = v, asmField = f;
            if (f == "defines") {
                auto d = readDefines(*v, ctx, definesLine);
                if (!d) return nullptr;
                settings.defines = std::move(*d);
                continue;
            }
            const std::string value = v->isScalar() ? text(*v) : std::string();
            if (value.empty()) {
                ctx.error(v->lineOr(at), "program: " + f + ": names " +
                                             (f == "machine" ? "the machines (pc1500a, or pc1500, pc1500a)"
                                                             : "the module (ce163f; none: no module)") +
                                             ", in place of the source's ." + f + ".");
                return nullptr;
            }
            if (f == "machine") settings.machine = value;
            else settings.mem[f == "mem" ? 0 : f == "mem1" ? 1 : 2] = value;
        }
    const int asmLine = asmNode ? asmNode->lineOr(at) : at;
    const std::string onlyAsm = "program: " + asmField + ": goes with an assembly source (file: X.asm); ";
    if (textNode) {
        if (asmNode) {
            ctx.error(asmLine, onlyAsm + "text: is BASIC.");
            return nullptr;
        }
        // A listing in the preset loads as the same listing in a file
        // would, and is told now as a file is.
        const int textLine = textNode->lineOr(at);
        const std::string lines = textNode->isScalar() ? programLines(textNode->scalar) : std::string();
        if (lines.empty()) {
            ctx.error(textLine, "program: text: needs the lines of a BASIC program below it.");
            return nullptr;
        }
        if (address || length) {
            ctx.error((address ? *address : *length).lineOr(at), onlyCode + "text: is BASIC.");
            return nullptr;
        }
        ProgramBytes program(lines.begin(), lines.end());
        const ProgramClass kind = loader.classify(program);
        if (kind.form != ProgramForm::Listing) {
            ctx.error(textLine, "program: text: is " + (kind.words.empty() ? std::string("no program") : kind.words) +
                                    ", not a BASIC listing.");
            return nullptr;
        }
        item->bytes = std::move(program);
        return item;
    }
    // file: is read and told now.
    const int fileLine = file->lineOr(at);
    const std::string path = file->isScalar() ? text(*file) : std::string();
    if (path.empty()) {
        ctx.error(fileLine, "program: file: needs a path.");
        return nullptr;
    }
    auto bytes = ctx.readFile(path, fileLine);   // without a folder a relative path is refused
    if (!bytes) return nullptr;
    const std::string name = lastPartOf(path);
    item->name = path;
    // An assembly source loads as the file it assembles into.
    if (isAssemblySource(loader, *bytes, name)) {
        auto assembled = assembledFor(loader, ctx, path, *bytes, settings);
        if (const auto* why = std::get_if<std::string>(&assembled)) {
            ctx.error(fileLine, "program: " + *why);
            return nullptr;
        }
        AssembledProgram& a = std::get<AssembledProgram>(assembled);
        // A misspelt name would load the source's default unnoticed.
        if (!a.unusedDefines.empty()) {
            ctx.error(definesLine, "program: defines: " + name + " has no " + a.unusedDefines.front() + " ?= ….");
            return nullptr;
        }
        bytes = std::move(a.bytes);
        item->usage = std::move(a.usage);
        item->machines = std::move(a.machines);
    } else if (asmNode) {
        ctx.error(asmLine, onlyAsm + name + " is none.");
        return nullptr;
    }
    auto image = loader.image(*bytes, 0);   // a container: its first program
    if (const auto* why = std::get_if<std::string>(&image)) {
        ctx.error(fileLine, "program: " + name + ": " + *why);
        return nullptr;
    }
    ProgramBytes& program = std::get<ProgramBytes>(image);
    const ProgramClass kind = loader.classify(program);
    switch (kind.form) {
        case ProgramForm::Listing:
        case ProgramForm::Tokenized: item->way = ProgramWay::LoadBasic; break;
        case ProgramForm::Code: item->way = ProgramWay::Code; break;
        case ProgramForm::Empty:
            ctx.error(fileLine, "program: " + name + " is empty.");
            return nullptr;
        case ProgramForm::Other:
            ctx.error(fileLine, "program: " + name + " is " + (kind.words.empty() ? std::string("no program") : kind.words) +
                                    ", not a program.");
            return nullptr;
    }
    if (item->way != ProgramWay::Code && (address || length)) {
        ctx.error((address ? *address : *length).lineOr(at), onlyCode + name + " is BASIC.");
        return nullptr;
    }
    item->bytes = std::move(program);
    return item;
}

} // namespace

std::string programLines(const std::string& block) {
    std::istringstream in(block);
    std::string out;
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::size_t first = line.find_first_not_of(' ');
        if (first == std::string::npos || line[first] == '#') continue;
        out += line + "\n";
    }
    return out;
}

void addProgramSection(presets::Vocabulary& v, ProgramLoaderOf loader, ProgramPart* shows) {
    v.add(presets::SectionDef{"program", [loader = std::move(loader), shows](const YamlNode& n, ReadContext& ctx) {
                                  return readProgram(n, ctx, loader(ctx.model().model), shows);
                              }});
}

} // namespace calcu::opening
