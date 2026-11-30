#include "opening/ProgramSection.hpp"

#include "formats/Flow.hpp"
#include "formats/Number.hpp"
#include "presets/Engine.hpp"
#include "presets/Reader.hpp"
#include "sessions/LibraryTopics.hpp"
#include "typing/Awaitable.hpp"
#include <algorithm>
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

int lineOf(const YamlNode& n, int fallback) { return n.line ? n.line : fallback; }

std::string text(const YamlNode& n) { return formats::scalarText(n); }

std::string lastPartOf(const std::string& path) {
    const std::size_t slash = path.find_last_of("/\\:");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// "a", "a and b", "a, b and c".
std::string joined(const std::vector<std::string>& v) {
    std::string out;
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i > 0) out += i + 1 == v.size() ? " and " : ", ";
        out += v[i];
    }
    return out;
}

enum class ProgramWay { LoadBasic, TypeIn, Code };

class ProgramItem final : public Item {
public:
    explicit ProgramItem(ProgramLoader& l) : loader(l) {}
    ProgramLoader& loader;
    ProgramWay way = ProgramWay::LoadBasic;
    ProgramBytes bytes;   // LoadBasic, Code
    std::string listing;  // TypeIn
    std::string name;     // the file as written; empty for text:
    CodeChoice choice;

    Task<ItemResult> carryOut(RunContext& run) override {
        machine::Machine* m = run.machine();
        if (!m) co_return ItemResult{false, sessions::kNoMachine, {}};
        switch (way) {
            case ProgramWay::LoadBasic: {
                const std::string refused = loader.loadBasic(*m, bytes, run.session().appLog());
                if (!refused.empty()) co_return failed(programRefusal(name, refused));
                co_return ItemResult{};
            }
            case ProgramWay::Code: {
                auto loaded = loader.loadCode(*m, bytes, choice);
                if (const auto* why = std::get_if<std::string>(&loaded)) co_return failed(programRefusal(name, *why));
                const CodeLoaded& code = std::get<CodeLoaded>(loaded);
                run.progress("  program: " + code.reply.summary);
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
            case ProgramWay::TypeIn: {
                typing::TypingEngine* engine = run.typing();
                if (!engine) co_return failed("This product types no keys.");
                const TypedIn r = co_await loader.typeIn(run.op(), *engine, *m, listing);
                if (r.ok) co_return ItemResult{};
                co_return failed(typedInReason(r));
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

// A key given twice inside the block is refused.
bool twice(const YamlNode& block, ReadContext& ctx, int line) {
    std::set<std::string> seen;
    bool found = false;
    for (const auto& [k, v] : block.map)
        if (!seen.insert(k).second) {
            ctx.error(lineOf(v, line), "program: " + k + ": is given twice.");
            found = true;
        }
    return found;
}

std::unique_ptr<Item> readProgram(const YamlNode& n, ReadContext& ctx, ProgramLoader& loader) {
    const ProgramLoader::Capabilities can = loader.capabilities();
    const int at = n.line;
    if (!n.isMap() || n.map.empty()) {
        ctx.error(at, can.typesIn ? "program: is a block with file: or text:." : "program: is a block with file:.");
        return nullptr;
    }
    if (twice(n, ctx, at)) return nullptr;
    std::vector<std::string> fields{"file"};
    if (can.typesIn) fields.insert(fields.end(), {"text", "typed"});
    fields.push_back("address");
    if (can.takesLength) fields.push_back("length");
    bool ok = true;
    for (const auto& [k, v] : n.map)
        if (std::find(fields.begin(), fields.end(), k) == fields.end()) {
            ctx.error(lineOf(v, at), "program: has no field " + k + "; its fields are " + joined(fields) + ".");
            ok = false;
        }
    if (!ok) return nullptr;
    const YamlNode* file = n.find("file");
    const YamlNode* textNode = n.find("text");
    const YamlNode* typed = n.find("typed");
    const YamlNode* address = n.find("address");
    const YamlNode* length = n.find("length");
    if (!file == !textNode) {
        ctx.error(at, "program: takes exactly one of file: and text:.");
        return nullptr;
    }
    auto item = std::make_unique<ProgramItem>(loader);
    if (textNode) {
        if (typed || address || length) {
            std::vector<std::string> keys{"typed:", "address:"};
            if (can.takesLength) keys.push_back("length:");
            ctx.error(at, "program: text: is typed in; " + joined(keys) + " go with file:.");
            return nullptr;
        }
        const std::string lines = textNode->isScalar() ? programLines(textNode->scalar) : std::string();
        if (lines.empty()) {
            ctx.error(lineOf(*textNode, at), "program: text: needs the lines of a BASIC program below it.");
            return nullptr;
        }
        item->way = ProgramWay::TypeIn;
        item->listing = lines;
        return item;
    }
    // file: is read and told now.
    const int fileLine = lineOf(*file, at);
    const std::string path = file->isScalar() ? text(*file) : std::string();
    if (path.empty()) {
        ctx.error(fileLine, "program: file: needs a path.");
        return nullptr;
    }
    bool typeIn = false;
    if (typed) {
        const std::string t = typed->isScalar() ? text(*typed) : std::string();
        if (t != "true" && t != "false") {
            ctx.error(lineOf(*typed, at), "program: typed: is true or false.");
            return nullptr;
        }
        typeIn = t == "true";
    }
    if (address) {
        const auto a = address->isScalar() ? formats::parseNumber(text(*address)) : std::nullopt;
        if (!a || *a < 0 || *a > 0xFFFF) {
            ctx.error(lineOf(*address, at), "program: address: is a number from 0 to &FFFF.");
            return nullptr;
        }
        item->choice.address = static_cast<std::uint32_t>(*a);
    }
    if (length) {
        const auto l = length->isScalar() ? formats::parseNumber(text(*length)) : std::nullopt;
        if (!l || *l < 0) {
            ctx.error(lineOf(*length, at), "program: length: is a number of bytes.");
            return nullptr;
        }
        item->choice.length = static_cast<std::size_t>(*l);
    }
    auto bytes = ctx.readFile(path, fileLine);   // without a folder a relative path is refused
    if (!bytes) return nullptr;
    const std::string name = lastPartOf(path);
    item->name = path;
    auto image = loader.image(*bytes, 0);   // a container: its first program
    if (const auto* why = std::get_if<std::string>(&image)) {
        ctx.error(fileLine, "program: " + name + ": " + *why);
        return nullptr;
    }
    ProgramBytes& program = std::get<ProgramBytes>(image);
    const ProgramClass kind = loader.classify(program);
    switch (kind.form) {
        case ProgramForm::Listing:
            item->way = typeIn ? ProgramWay::TypeIn : ProgramWay::LoadBasic;
            break;
        case ProgramForm::Tokenized:
            if (typeIn) {
                ctx.error(lineOf(*typed, at),
                          "program: " + name + " is tokenized BASIC; only a listing can be typed in (typed: true).");
                return nullptr;
            }
            item->way = ProgramWay::LoadBasic;
            break;
        case ProgramForm::Code:
            if (typeIn) {
                ctx.error(lineOf(*typed, at),
                          "program: " + name + " is machine code; only a BASIC listing can be typed in (typed: true).");
                return nullptr;
            }
            item->way = ProgramWay::Code;
            break;
        case ProgramForm::Empty:
            ctx.error(fileLine, "program: " + name + " is empty.");
            return nullptr;
        case ProgramForm::Text:
        case ProgramForm::Other:
            ctx.error(fileLine, "program: " + name + " is " + (kind.words.empty() ? std::string("no program") : kind.words) +
                                    ", not a program.");
            return nullptr;
    }
    if (item->way != ProgramWay::Code && (address || length)) {
        ctx.error(lineOf(address ? *address : *length, at),
                  std::string(can.takesLength ? "program: address: and length: go" : "program: address: goes") +
                      " with machine code; " + name + " is BASIC.");
        return nullptr;
    }
    if (item->way == ProgramWay::TypeIn) item->listing = programLines(std::string(program.begin(), program.end()));
    else item->bytes = std::move(program);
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

void addProgramSection(presets::Vocabulary& v, ProgramLoader& loader) {
    v.add(presets::SectionDef{"program", [&loader](const YamlNode& n, ReadContext& ctx) {
                                  return readProgram(n, ctx, loader);
                              }});
}

} // namespace calcu::opening
