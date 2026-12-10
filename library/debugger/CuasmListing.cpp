#include "debugger/CuasmListing.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>

#include "files/Files.hpp"
#include "sessions/Json.hpp"

namespace calcu::debugger {

using sessions::Value;

namespace {

constexpr const char* kFormat = "calcu-asm-debug";

struct Phase {
    std::int64_t output, load, run, size;
};

const Value::Array& arrayOf(const Value& v, std::string_view key) {
    static const Value::Array kNone;
    const Value* a = sessions::member(v, key);
    return a && a->elements() ? *a->elements() : kNone;
}

// The bank of an output as text: a number, a name, or "" for none.
std::string bankText(const Value& output) {
    const Value* b = sessions::member(output, "bank");
    if (!b || b->isNull()) return {};
    if (const std::string* s = b->string()) return *s;
    if (const std::int64_t* i = b->integer()) return std::to_string(*i);
    return {};
}

// The text of a `.dbg.json` as JSON.
std::optional<Value> documentOf(const std::vector<std::string>& text) {
    std::string whole;
    for (const std::string& line : text) whole += line + '\n';
    return sessions::parseJson(whole);
}

// The format and version this reader takes; false with `why`.
bool knownRecord(const Value& doc, std::string* why) {
    if (!sessions::isObject(&doc)) *why = "not JSON";
    else if (sessions::textOf(doc, "format") != kFormat) *why = std::string("not ") + kFormat;
    else if (const std::int64_t v = sessions::intOf(doc, "version"); v != 1)
        *why = std::string(kFormat) + " version " + std::to_string(v) + " is not read (only 1)";
    else return true;
    return false;
}

// Each symbol with a value of 0..FFFF (constants beyond are no address).
void forEachSymbol(const Value& doc, const std::function<void(const Value& s, const std::string& name, std::uint16_t value)>& each) {
    for (const Value& s : arrayOf(doc, "symbols")) {
        const std::string name = sessions::textOf(s, "name");
        const Value* v = sessions::member(s, "value");
        const std::int64_t* value = v ? v->integer() : nullptr;
        if (name.empty() || !value || *value < 0 || *value > 0xFFFF) continue;
        each(s, name, std::uint16_t(*value));
    }
}

} // namespace

bool detectCuasm(const std::vector<std::string>& text) {
    const std::string tag = std::string("\"") + kFormat + "\"";
    for (std::size_t i = 0; i < text.size() && i < 5; ++i)
        if (text[i].find("\"format\"") != std::string::npos && text[i].find(tag) != std::string::npos) return true;
    return false;
}

namespace {

// An output's bytes: from its plain file (a `.dbg.json`) or from `data` (a
// record in a request). Empty optional: `why` says what failed.
using OutputBytes = std::function<std::optional<std::vector<std::uint8_t>>(const Value& output, std::string* why)>;

// The record `doc`, its paths relative to `dir`, into `out`; false with `why`.
bool readRecord(const Value& doc, const std::string& dir, const OutputBytes& bytesOf, CuasmProgram* out,
                std::string* why) {
    auto fail = [&](const std::string& text) {
        *why = text;
        return false;
    };
    if (!knownRecord(doc, why)) return false;
    Listing& listing = out->listing;
    listing.format = "cuasm";

    // Sources by id; the main source is id 0.
    std::vector<int> fileOfSource;
    for (const Value& s : arrayOf(doc, "sources")) {
        const std::int64_t id = sessions::intOf(s, "id", -1);
        const std::string path = sessions::textOf(s, "path");
        if (id < 0 || path.empty()) return fail("a source without id or path");
        if (std::size_t(id) >= fileOfSource.size()) fileOfSource.resize(std::size_t(id) + 1, -1);
        fileOfSource[std::size_t(id)] = int(listing.files.size());
        listing.files.push_back(absolutePath(path, dir));
    }
    if (listing.files.empty()) return fail("no sources");
    auto fileOf = [&](std::int64_t src) {
        return src >= 0 && std::size_t(src) < fileOfSource.size() ? fileOfSource[std::size_t(src)] : -1;
    };

    std::vector<CuasmProgram::Output>& outputs = out->outputs;
    std::set<std::string> banks;
    for (const Value& o : arrayOf(doc, "outputs")) {
        CuasmProgram::Output put;
        put.start = std::uint32_t(sessions::intOf(o, "start"));
        put.bank = bankText(o);
        std::optional<std::vector<std::uint8_t>> bytes = bytesOf(o, why);
        if (!bytes) return false;
        if (std::int64_t(bytes->size()) != sessions::intOf(o, "size", -1))
            return fail("the output " + absolutePath(sessions::textOf(o, "file"), dir) +
                        " is not the size the debug info gives (built again since?)");
        put.bytes = std::move(*bytes);
        outputs.push_back(std::move(put));
    }

    std::vector<Phase> phases;
    for (const Value& p : arrayOf(doc, "phases"))
        phases.push_back({sessions::intOf(p, "output", -1), sessions::intOf(p, "load"), sessions::intOf(p, "run"),
                          sessions::intOf(p, "size")});

    // The columns of `lines`, by name.
    int cOutput = -1, cAddr = -1, cLen = -1, cSource = -1, cLine = -1;
    const Value::Array& fields = arrayOf(doc, "lines_fields");
    for (std::size_t i = 0; i < fields.size(); ++i) {
        const std::string* f = fields[i].string();
        if (!f) continue;
        if (*f == "output") cOutput = int(i);
        else if (*f == "run_addr") cAddr = int(i);
        else if (*f == "len") cLen = int(i);
        else if (*f == "source") cSource = int(i);
        else if (*f == "line") cLine = int(i);
    }
    const Value::Array& rows = arrayOf(doc, "lines");
    if (!rows.empty() && (cOutput < 0 || cAddr < 0 || cLen < 0 || cSource < 0 || cLine < 0))
        return fail("lines_fields lacks output, run_addr, len, source or line");

    for (const Value& row : rows) {
        const Value::Array* r = row.elements();
        auto field = [&](int c) -> std::int64_t {
            const std::int64_t* v = r && std::size_t(c) < r->size() ? (*r)[std::size_t(c)].integer() : nullptr;
            return v ? *v : -1;
        };
        const std::int64_t o = field(cOutput), addr = field(cAddr), len = field(cLen), src = field(cSource),
                           line = field(cLine);
        if (o < 0 || std::size_t(o) >= outputs.size() || addr < 0 || addr > 0xFFFF || len <= 0 || fileOf(src) < 0 ||
            line <= 0)
            return fail("a line that names no output, source or address");
        const CuasmProgram::Output& put = outputs[std::size_t(o)];
        std::int64_t at = addr - std::int64_t(put.start);   // its offset in the output: by its load address
        for (const Phase& p : phases)
            if (p.output == o && addr >= p.run && addr < p.run + p.size)
                at = p.load - std::int64_t(put.start) + (addr - p.run);
        if (at < 0 || at + len > std::int64_t(put.bytes.size())) return fail("a line outside its output");
        ListingLine l;
        l.addr = std::uint16_t(addr);
        l.bytes.assign(put.bytes.begin() + at, put.bytes.begin() + at + len);
        l.file = fileOf(src);
        l.line = int(line);
        listing.lines.push_back(std::move(l));
        banks.insert(put.bank);
    }
    if (banks.size() > 1)
        listing.warnings.push_back("lines of " + std::to_string(banks.size()) +
                                   " banks in one listing; a binding sees them all at their addresses");

    forEachSymbol(doc, [&](const Value& s, const std::string& name, std::uint16_t value) {
        listing.symbols[name] = value;
        const std::string kind = sessions::textOf(s, "kind");
        if (kind == "label" || kind == "local")
            out->labels.push_back({name, value, std::max(0, fileOf(sessions::intOf(s, "source", -1))),
                                   int(std::max<std::int64_t>(0, sessions::intOf(s, "line")))});
    });
    if (listing.lines.empty() && listing.symbols.empty()) return fail("no code or symbols");

    // How the program starts. `breakpoints` came last of these fields: a
    // record without it is from an older cuasm and says nothing.
    if (sessions::member(doc, "breakpoints")) {
        ListingProgram program;
        const Value* entry = sessions::member(doc, "entry");
        program.hasEntry = entry && entry->integer();
        for (const Value& u : arrayOf(doc, "usage"))
            if (const std::string* line = u.string()) program.usage.push_back(*line);
        for (const Value& b : arrayOf(doc, "breakpoints")) {
            const std::int64_t v = sessions::intOf(b, "value", -1);
            if (v < 0 || v > 0xFFFF) return fail("a breakpoint that is no address");
            program.breakpoints.push_back(std::uint16_t(v));
        }
        listing.program = std::move(program);
    }
    return true;
}

} // namespace

bool parseCuasm(const std::string& path, const std::vector<std::string>& text, Listing* out, std::string* error) {
    const std::optional<Value> doc = documentOf(text);
    const std::string dir = directoryOf(absolutePath(path));
    const OutputBytes fromFile = [&dir](const Value& o, std::string* why) {
        const std::string file = absolutePath(sessions::textOf(o, "file"), dir);
        std::string problem;
        std::optional<std::vector<std::uint8_t>> bytes = files::readBytes(files::toPath(file), &problem);
        if (!bytes) *why = "cannot read the output " + file + ": " + problem;
        return bytes;
    };
    CuasmProgram program;
    std::string why = "not JSON";
    if (!doc || !readRecord(*doc, dir, fromFile, &program, &why)) {
        if (error) *error = path + ": " + why;
        return false;
    }
    *out = std::move(program.listing);
    for (std::string& w : out->warnings) w = path + ": " + w;
    return true;
}

bool cuasmSymbols(const std::vector<std::string>& text, std::map<std::string, std::uint16_t>* out, std::string* error) {
    const std::optional<Value> doc = documentOf(text);
    std::string why = "not JSON";
    if (!doc || !knownRecord(*doc, &why)) {
        if (error) *error = why;
        return false;
    }
    out->clear();
    forEachSymbol(*doc, [out](const Value&, const std::string& name, std::uint16_t value) { (*out)[name] = value; });
    return true;
}

bool readCuasmRecord(const Value& record, const std::string& dir, CuasmProgram* out, std::string* error) {
    const OutputBytes fromData = [](const Value& o, std::string* why) -> std::optional<std::vector<std::uint8_t>> {
        const Value* data = sessions::member(o, "data");
        const std::string* text = data ? data->string() : nullptr;
        if (!text) {
            *why = "an output has no data";
            return std::nullopt;
        }
        const std::string bytes = sessions::unbase64(*text);
        return std::vector<std::uint8_t>(bytes.begin(), bytes.end());
    };
    *out = CuasmProgram{};
    std::string why;
    if (!readRecord(record, dir, fromData, out, &why)) {
        if (error) *error = why;
        return false;
    }
    return true;
}

bool readCuasmRecord(const Value& record, const std::string& dir, const std::vector<std::vector<std::uint8_t>>& bytes,
                     CuasmProgram* out, std::string* error) {
    std::size_t next = 0;   // the outputs are read in order
    const OutputBytes given = [&bytes, &next](const Value&, std::string* why) -> std::optional<std::vector<std::uint8_t>> {
        if (next >= bytes.size()) {
            *why = "more outputs than images";
            return std::nullopt;
        }
        return bytes[next++];
    };
    *out = CuasmProgram{};
    std::string why;
    if (!readRecord(record, dir, given, out, &why)) {
        if (error) *error = why;
        return false;
    }
    return true;
}

} // namespace calcu::debugger
