#include "sharpdx/SharpDx.hpp"

#include <array>

#include "opening/ProgramLoader.hpp"
#include "sessions/Json.hpp"

namespace sharpdx {

Bytes take(std::uint8_t* out, std::size_t len) {
    Bytes v(out, out + len);
    sde_buf_free(out, len);
    return v;
}

std::string lastError(std::string_view fallback) {
    const char* e = sde_last_error();
    return e && *e ? std::string(e) : std::string(fallback);
}

std::optional<SdeFileInfo> fileInfo(const Bytes& bytes) {
    SdeFileInfo fi{};
    if (sde_file_info(bytes.data(), bytes.size(), &fi) != SDE_OK || fi.kind == nullptr) return std::nullopt;
    return fi;
}

Tokenized tokenize(SdeDevice device, const Bytes& listing, const std::optional<std::string>& tapeName) {
    Tokenized t;
    std::uint8_t* out = nullptr;
    std::size_t len = 0;
    // SDE_SEGMENT_MARKER_MEMORY: a `#SEGMENT` line (two programs, each
    // numbered on its own, one after the other) becomes the bare FF the ROM
    // stores in the program area, not the FF 00 00 a serial SAVE sends.
    if (sde_tokenize(device, tapeName ? 1 : 0, SDE_SEGMENT_MARKER_MEMORY, tapeName ? tapeName->c_str() : nullptr,
                     listing.data(), listing.size(), &out, &len) != SDE_OK) {
        t.error = lastError("libsharpdx gave no reason");
        return t;
    }
    t.bytes = take(out, len);
    t.ok = true;
    return t;
}

Lines detokenize(SdeDevice device, const Bytes& records) {
    Lines l;
    std::uint8_t* out = nullptr;
    std::size_t len = 0;
    if (sde_detokenize(device, records.data(), records.size(), SDE_LINE_ENDING_LF, &out, &len) != SDE_OK) {
        l.error = lastError("the program lines do not de-tokenize");
        return l;
    }
    const std::string text(reinterpret_cast<const char*>(out), len);
    sde_buf_free(out, len);
    std::size_t from = 0;
    while (from < text.size()) {
        const std::size_t nl = text.find('\n', from);
        const std::size_t to = nl == std::string::npos ? text.size() : nl;
        l.lines.push_back(text.substr(from, to - from));
        from = to + 1;
    }
    l.ok = true;
    return l;
}

std::string words(std::string_view token) {
    if (token == "text") return "plain text";
    if (token.starts_with("wav")) return "a cassette recording";
    if (token == "basic-pc1500" || token == "ml-lh5801") return "a PC-1500 file (CE-158 header)";
    if (token == "basic-pc1600" || token == "ml-z80") return "a PC-1600 file";
    if (token == "basic-pc1403" || token == "ml-sc61860") return "a PC-1403 tape image";
    if (token == "data-pc1403") return "PC-1403 PRINT# data";
    if (token == "reserve") return "a Reserve Area (CE-158 header)";
    if (token == "reserve-text") return "a Reserve Area as text";
    if (token == "variables") return "variables (CE-158 header)";
    if (token == "variables-text") return "variables as text";
    return std::string(token);
}

std::string holdsRefusal(std::string_view token, Wanted wanted, std::string_view machine) {
    const std::string who = machine.empty() ? std::string() : std::string(machine) + " ";
    return "This file holds " + words(token) +
           (wanted == Wanted::Code ? ", not " + who + "machine code." : ", not a " + who + "BASIC program.");
}

namespace {

const char* cpuName(Cpu cpu) {
    switch (cpu) {
    case Cpu::Sc61860: return "sc61860";
    case Cpu::Lh5801: return "lh5801";
    case Cpu::Lh5803: return "lh5803";
    case Cpu::Z80: return "z80";
    case Cpu::Z80u: return "z80u";
    }
    return "none";
}

Flow flowOf(cuasm_flow f) {
    switch (f) {
    case CUASM_FLOW_NONE: return Flow::None;
    case CUASM_FLOW_JUMP: return Flow::Jump;
    case CUASM_FLOW_COND_JUMP: return Flow::CondJump;
    case CUASM_FLOW_CALL: return Flow::Call;
    case CUASM_FLOW_COND_CALL: return Flow::CondCall;
    case CUASM_FLOW_VECTOR: return Flow::Vector;
    case CUASM_FLOW_RETURN: return Flow::Return;
    case CUASM_FLOW_COND_RETURN: return Flow::CondReturn;
    case CUASM_FLOW_HALT: return Flow::Halt;
    case CUASM_FLOW_INDIRECT: return Flow::Indirect;
    }
    return Flow::None;
}

// The name callback's state: the text handed out stays valid until the
// next call, as cuasm_name_fn asks.
struct Names {
    const AddressName& name;
    std::string held;
};

const char* nameOf(void* ctx, std::uint16_t address) {
    auto* n = static_cast<Names*>(ctx);
    try {   // nothing may unwind into libsharpdx
        n->held = n->name(address);
    } catch (...) {
        return nullptr;
    }
    return n->held.c_str();
}

}  // namespace

std::optional<Instruction> decode(Cpu cpu, std::uint16_t address, const CodeFetch& fetch, const AddressName& name) {
    constexpr std::size_t kMost = 5;   // the LH5801's longest; cuasm_decode needs no more
    std::array<std::uint8_t, kMost> bytes{};
    std::size_t have = 0, want = 1;
    Names names{name, {}};
    for (;;) {
        for (; have < want; ++have) bytes[have] = fetch(static_cast<std::uint16_t>(address + have));
        cuasm_insn out{};
        const std::int32_t r =
            cuasm_decode(cpuName(cpu), address, bytes.data(), have, name ? nameOf : nullptr, &names, &out);
        if (r == 0) {
            Instruction i;
            i.text = out.text;
            i.len = out.len;
            i.flow = flowOf(out.flow);
            if (out.has_target) i.target = out.target;
            i.undoc = out.undoc;
            i.data = out.data;
            return i;
        }
        if (r < 0 || static_cast<std::size_t>(r) <= have || static_cast<std::size_t>(r) > kMost) return std::nullopt;
        want = static_cast<std::size_t>(r);
    }
}

// ── cuasm's assembler ────────────────────────────────────────────────

namespace {

using calcu::sessions::boolOf;
using calcu::sessions::textOf;
using calcu::sessions::Value;

// The reader's state: the bytes handed out stay valid until the next call,
// as cuasm_read_fn asks.
struct Reads {
    const ReadFile& read;
    Bytes held;
};

const std::uint8_t* readOf(void* ctx, const char* path, std::size_t* len) {
    auto* r = static_cast<Reads*>(ctx);
    std::optional<Bytes> got;
    try {   // nothing may unwind into libsharpdx
        got = r->read(path);
    } catch (...) {
        return nullptr;
    }
    if (!got) return nullptr;
    r->held = std::move(*got);
    *len = r->held.size();
    // An empty file is a pointer all the same.
    static const std::uint8_t kNone = 0;
    return r->held.empty() ? &kNone : r->held.data();
}

// sessions::intOf as an int.
int intAt(const Value& v, std::string_view key) { return static_cast<int>(calcu::sessions::intOf(v, key)); }

const Value::Array& elementsOf(const Value& v, std::string_view key) {
    static const Value::Array kNone;
    const Value* m = v.find(key);
    return m && m->elements() ? *m->elements() : kNone;
}

}  // namespace

Assembly assemble(const AssembleRequest& request, const ReadFile& read) {
    Value::Array dirs;
    for (const std::string& d : request.includeDirs) dirs.push_back(Value(d));
    Value::Array defines;
    for (const std::string& d : request.defines) defines.push_back(Value(d));
    Value::Object o{{"source", Value(request.source)}, {"debug", Value(request.debug)},
                    {"include_dirs", Value(std::move(dirs))}, {"defines", Value(std::move(defines))}};
    if (!request.formats.empty()) o.push_back({"formats", Value(request.formats)});
    if (!request.machine.empty()) o.push_back({"machine", Value(request.machine)});
    static constexpr const char* kSlots[3] = {"mem", "mem1", "mem2"};
    for (std::size_t i = 0; i < request.mem.size(); ++i)
        if (!request.mem[i].empty()) o.push_back({kSlots[i], Value(request.mem[i])});
    const std::string json = calcu::sessions::writeJson(Value(std::move(o)));

    Reads reads{read, {}};
    char* answer = cuasm_assemble(json.c_str(), readOf, &reads);
    const std::optional<Value> v = calcu::sessions::parseJson(answer ? std::string_view(answer) : std::string_view());
    cuasm_free(answer);

    Assembly a;
    if (!v || !v->members()) {
        a.error = "libsharpdx's assembler gave no answer";
        a.rendered = "cuasm: error: " + a.error + "\n";
        return a;
    }
    a.ok = boolOf(*v, "ok");
    a.exit = intAt(*v, "exit");
    a.error = textOf(*v, "error");
    a.rendered = textOf(*v, "rendered");
    for (const Value& d : elementsOf(*v, "diagnostics"))
        a.diagnostics.push_back({textOf(d, "severity"), textOf(d, "file"), intAt(d, "line"),
                                 intAt(d, "col"), textOf(d, "message")});
    for (const Value& s : elementsOf(*v, "sources"))
        if (s.string()) a.sources.push_back(*s.string());
    for (const Value& f : elementsOf(*v, "files")) {
        const std::string bytes = calcu::sessions::unbase64(textOf(f, "base64"));
        a.files.push_back({textOf(f, "path"), Bytes(bytes.begin(), bytes.end())});
    }
    if (const Value* program = v->find("program")) {
        for (const Value& line : elementsOf(*program, "usage"))
            if (line.string()) a.usage.push_back(*line.string());
        for (const Value& m : elementsOf(*program, "machines"))
            if (m.string()) a.machines.push_back(*m.string());
    }
    return a;
}

calcu::opening::Assembly assembleForLoader(const std::string& path, std::string_view formats, bool debug,
                                           const ReadFile& read, const calcu::opening::AssemblySettings& settings) {
    AssembleRequest request;
    request.source = path;
    request.defines = settings.defines;
    request.machine = settings.machine;
    request.mem = settings.mem;
    request.formats = std::string(formats);
    request.debug = debug;
    const Assembly a = assemble(request, read);
    calcu::opening::Assembly out;
    out.ok = a.ok;
    out.rendered = a.rendered;
    for (const Diagnostic& d : a.diagnostics) out.diagnostics.push_back({d.severity, d.file, d.line, d.message});
    for (const OutFile& f : a.files) out.files.push_back({f.path, f.bytes});
    out.usage = a.usage;
    out.machines = a.machines;
    return out;
}

}  // namespace sharpdx
