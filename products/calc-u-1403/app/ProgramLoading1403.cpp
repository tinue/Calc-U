#include "ProgramLoading1403.hpp"

#include <cstdio>
#include <memory>
#include <set>

#include "Program/ProgramLoader.hpp"
#include "formats/Flow.hpp"
#include "formats/Number.hpp"
#include "opening/Classify.hpp"
#include "presets/Engine.hpp"
#include "presets/Reader.hpp"
#include "sessions/LibraryTopics.hpp"

namespace c1403 {

namespace {

using calcu::formats::YamlNode;
using calcu::presets::After;
using calcu::presets::Item;
using calcu::presets::ItemResult;
using calcu::presets::ReadContext;
using calcu::presets::RunContext;
using calcu::sessions::Task;

std::string hex(std::uint32_t a) {
    char b[8];
    std::snprintf(b, sizeof b, "&%04X", static_cast<unsigned>(a));
    return b;
}

std::string lowerName(std::string_view name) {
    std::string s(name);
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

std::string fileNameOf(const std::string& path) {
    const std::size_t slash = path.find_last_of("/\\:");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

int lineOf(const YamlNode& n, int fallback) { return n.line ? n.line : fallback; }

// ---- program: ----

class ProgramItem final : public Item {
public:
    std::vector<std::uint8_t> bytes;
    program::Wanted wanted = program::Wanted::Basic;
    std::optional<std::uint16_t> address;
    std::string path;   // as written

    Task<ItemResult> carryOut(RunContext& run) override {
        calcu::machine::Machine* m = run.machine();
        if (!m) co_return ItemResult{false, calcu::sessions::kNoMachine, {}};
        std::string summary;
        const std::string why = loadProgram(*m, bytes, wanted, address, &summary);
        if (!why.empty()) co_return ItemResult{false, fileNameOf(path) + ": " + why, {}};
        run.progress("  program: " + summary);
        co_return ItemResult{};
    }
    After after() const override { return After::Idle; }
    bool needsRunningMachine() const override { return true; }
    std::string logText() const override { return "program: " + path; }
};

std::unique_ptr<Item> readProgram(const YamlNode& n, ReadContext& ctx) {
    const int at = n.line;
    if (!n.isMap() || n.map.empty()) {
        ctx.error(at, "program: is a block with file:.");
        return nullptr;
    }
    std::set<std::string> seen;
    for (const auto& [k, v] : n.map) {
        if (!seen.insert(k).second) {
            ctx.error(lineOf(v, at), "program: " + k + ": is given twice.");
            return nullptr;
        }
        if (k != "file" && k != "address") {
            ctx.error(lineOf(v, at), "program: has no field " + k + "; its fields are file and address.");
            return nullptr;
        }
    }
    const YamlNode* file = n.find("file");
    const YamlNode* address = n.find("address");
    if (!file) {
        ctx.error(at, "program: needs file:.");
        return nullptr;
    }
    auto item = std::make_unique<ProgramItem>();
    const int fileLine = lineOf(*file, at);
    item->path = file->isScalar() ? calcu::formats::scalarText(*file) : std::string();
    if (item->path.empty()) {
        ctx.error(fileLine, "program: file: needs a path.");
        return nullptr;
    }
    if (address) {
        const auto a = address->isScalar() ? calcu::formats::parseNumber(calcu::formats::scalarText(*address)) : std::nullopt;
        if (!a || *a < 0 || *a > 0xFFFF) {
            ctx.error(lineOf(*address, at), "program: address: is a number from 0 to &FFFF.");
            return nullptr;
        }
        item->address = static_cast<std::uint16_t>(*a);
    }
    auto bytes = ctx.readFile(item->path, fileLine);
    if (!bytes) return nullptr;
    item->wanted = wantedFor(*bytes, lowerName(fileNameOf(item->path)));
    // What the file is, told now: a file that is no program is the preset's error.
    const program::ProgramFile f = program::read(*bytes, item->wanted);
    if (!f.refusal.empty()) {
        ctx.error(fileLine, "program: " + fileNameOf(item->path) + ": " + f.refusal);
        return nullptr;
    }
    if (item->wanted == program::Wanted::Basic && address) {
        ctx.error(lineOf(*address, at), "program: address: goes with machine code; " + fileNameOf(item->path) + " is BASIC.");
        return nullptr;
    }
    if (item->wanted == program::Wanted::Code && !address && f.kind != program::Kind::TapeCode) {
        ctx.error(fileLine, "program: " + fileNameOf(item->path) + " is machine code without a header; it needs address:.");
        return nullptr;
    }
    item->bytes = std::move(*bytes);
    return item;
}

} // namespace

program::Wanted wantedFor(const std::vector<std::uint8_t>& bytes, std::string_view lowerName) {
    if (program::read(bytes, program::Wanted::Code).kind == program::Kind::TapeCode) return program::Wanted::Code;
    return lowerName.ends_with(".bin") ? program::Wanted::Code : program::Wanted::Basic;
}

std::string loadProgram(calcu::machine::Machine& m, const std::vector<std::uint8_t>& bytes, program::Wanted wanted,
                        std::optional<std::uint16_t> address, std::string* summary) {
    ProgramMemory* memory = calcu::machine::first<ProgramMemory>(m);
    if (!memory) return "This machine takes no program.";
    const program::Loaded l = program::loadFile(*memory, bytes, wanted, address);
    if (!l.ok) return l.refusal;
    if (summary)
        *summary = (wanted == program::Wanted::Basic ? "BASIC " : "code ") + hex(l.start) + "-" + hex(l.end);
    return {};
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

void addProgramSection(calcu::presets::Vocabulary& v) { v.add(calcu::presets::SectionDef{"program", readProgram}); }

// ---- the harness's file kinds ----

std::string_view ProgramFileKind1403::name() const {
    return wanted_ == program::Wanted::Basic ? "basic-program" : "machine-code-program";
}

bool ProgramFileKind1403::takesName(std::string_view n) const {
    if (wanted_ == program::Wanted::Code) return n.ends_with(".bin") || n.ends_with(".tap");
    return n.ends_with(".bas") || n.ends_with(".tap") || n.ends_with(".img");
}

bool ProgramFileKind1403::takes(const calcu::opening::OpenedFile& f) const {
    const std::string n = lowerName(calcu::opening::fileNameOf(f));
    if (!f.bytes || !takesName(n)) return false;
    return wantedFor(*f.bytes, n) == wanted_;
}

calcu::sessions::CommandOutcome ProgramFileKind1403::open(const calcu::opening::OpenedFile& f, calcu::opening::Way,
                                                          calcu::sessions::SessionContext& ctx) {
    if (ctx.busy()) return calcu::sessions::Refused{calcu::sessions::kAnotherOperationRuns};
    if (!ctx.machine()) return calcu::sessions::Refused{calcu::sessions::kNoMachine};
    const std::string why = loadProgram(*ctx.machine(), *f.bytes, wanted_, std::nullopt);
    if (!why.empty()) return calcu::sessions::Refused{calcu::opening::fileNameOf(f) + ": " + why};
    return calcu::sessions::Done{};
}

} // namespace c1403
