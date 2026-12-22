// The console's mini-assembler (MiniAsm.hpp) on the test processor, with an
// assembler of the test's own: the source it is given (`.cpu`, the symbols,
// `.org`, the lines split at `;` outside quotes), a symbol it refuses left
// out and the source assembled again, the write only where every cell is
// writable, the block's address and labels, undo. The products' DAP tests
// run it with cuasm.

#include <cstdint>
#include <cstdlib>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "TestCpu.hpp"
#include "TestHarness.hpp"
#include "debugger/MiniAsm.hpp"
#include "debugger/SourceMap.hpp"

namespace {

using namespace calcu::debugger;
using calcu::machine::DebugTargetId;
using calcu::machine::test::TestCpu;
using calcu::machine::test::TestProgram;

// cuasm in small: `NAME = 0xHHHH` lines (a name `a` is a register: an
// error there), `.org`, `byte N|NAME` one byte each, `lp:` labels; any other
// line is an error.
struct FakeAsm {
    std::vector<std::string> sources;   // each source it was given
    int calls = 0;
    std::optional<AsmAnswer> operator()(const std::string& path, const AsmRead& read) {
        ++calls;
        const auto bytes = read(path);
        AsmAnswer a;
        if (!bytes || read(path + "x")) return a;   // only the virtual source is served
        const std::string text(bytes->begin(), bytes->end());
        sources.push_back(text);
        std::istringstream in(text);
        std::string line;
        std::map<std::string, std::uint64_t> syms;
        std::vector<std::uint8_t> out;
        int n = 0;
        auto error = [&](int at) {
            a.diagnostics.push_back({"error", path, at});
            a.rendered += path + ":" + std::to_string(at) + ": error: " + line + "\n";
        };
        while (std::getline(in, line)) {
            ++n;
            if (line.rfind(".cpu ", 0) == 0 || line.rfind(".org ", 0) == 0) continue;
            if (const auto eq = line.find(" = "); eq != std::string::npos) {
                const std::string name = line.substr(0, eq);
                if (name == "a") error(n);
                syms[name] = std::strtoull(line.c_str() + eq + 3, nullptr, 0);
                continue;
            }
            std::string l = line;
            while (l.find(':') != std::string::npos && l.rfind("byte", 0) != 0) l = l.substr(l.find(':') + 1), l.erase(0, l.find_first_not_of(' '));
            if (l.empty()) continue;
            if (l.rfind("byte ", 0) != 0) {
                error(n);
                continue;
            }
            const std::string arg = l.substr(5);
            if (syms.count(arg)) out.push_back(static_cast<std::uint8_t>(syms[arg]));
            else out.push_back(static_cast<std::uint8_t>(std::strtoul(arg.c_str(), nullptr, 0)));
        }
        a.ok = a.diagnostics.empty();
        if (a.ok && !out.empty()) a.files.push_back({path.substr(0, path.size() - 4) + ".bin", out});
        return a;
    }
};

struct Rig {
    TestCpu cpu{{DebugTargetId{"test-cpu"}}, TestProgram{}};
    FakeAsm fake;
    MiniAsmSetup setup;
    attach::Tables keys;
    std::optional<MiniAssembler> asmr;
    std::map<std::string, std::uint16_t> symbols{{"a", 0x11}, {"TWO", 0x02}};
    bool stopped = true;
    Rig() {
        keys.listing = {{"bank", attach::Kind::Number, 3, {}, "bank "}};
        setup.cpus = {{"test", DebugTargetId{"test-cpu"}}};
        setup.keys = attach::forEveryModel(keys);
        setup.assemble = [this](const calcu::machine::ModelId&, const std::string& p, const AsmRead& r) { return fake(p, r); };
        asmr.emplace(&setup);
    }
    MiniAsmReply run(const std::string& line) {
        MiniAsmContext c;
        c.debugging = &cpu;
        c.stopped = stopped;
        c.symbols = [this](std::size_t, std::uint16_t, const Qualifier&, const MiniAsmContext::Each& each) {
            for (const auto& [n, v] : symbols) each(n, v);
        };
        c.expressions = [this](std::size_t t) {
            return expressionContext(cpu.target(t), [this](const std::string& n, std::int64_t* v) {
                const auto it = symbols.find(n);
                if (it == symbols.end()) return false;
                *v = it->second;
                return true;
            });
        };
        MiniAsmReply r = asmr->run(line, c);
        if (r.written)
            for (const auto& [n, v] : r.written->labels) symbols[n] = v;
        return r;
    }
    std::uint8_t at(std::uint64_t a) const { return cpu.memoryAt(a); }
};

} // namespace

// The source: `.cpu`, the symbols, `.org`, the lines split at `;` (not in
// quotes, nor a `'` after a name); a symbol the assembler refuses is left
// out and the source assembled again, and not offered again.
TEST(mini_asm_source_and_refused_symbols) {
    Rig r;
    const MiniAsmReply one = r.run("asm 0x40 byte TWO; byte 7");
    CHECK(one.error.empty());
    CHECK_EQ(r.fake.calls, 2);   // `a` refused, then without it
    CHECK(r.fake.sources.size() == 2 && r.fake.sources[0] == ".cpu test\nTWO = 0x0002\na = 0x0011\n.org 0x0040\nbyte TWO\nbyte 7\n");
    CHECK(r.fake.sources.size() == 2 && r.fake.sources[1] == ".cpu test\nTWO = 0x0002\n.org 0x0040\nbyte TWO\nbyte 7\n");
    CHECK_EQ(int(r.at(0x40)), 2);
    CHECK_EQ(int(r.at(0x41)), 7);
    CHECK(one.written && one.written->address == 0x40 && one.written->count == 2);
    CHECK(one.lines.size() == 2 && one.lines[0].rfind("0040  02", 0) == 0);
    r.run("asm 0x42 byte 1");
    CHECK_EQ(r.fake.calls, 3);   // `a` not offered again
    // Quotes keep their `;`, a `'` after a name opens none.
    r.run("asm 0x50 byte \"x;y\"; ex af, af'; byte 3");
    CHECK(r.fake.sources.back().find("byte \"x;y\"\nex af, af'\nbyte 3\n") != std::string::npos);
    CHECK(r.run("asm 0x50 byte 1; .org 0x60").error.find(".org") != std::string::npos);
}

// Only while stopped, only where every cell can be written (ROM: nothing
// written), ADDR an expression; `asm ADDR` a block whose lines go on at
// the next address, a failing one reported with the block going on there;
// its labels are symbols afterwards; undo newest first.
TEST(mini_asm_writes_blocks_and_undo) {
    Rig r;
    r.stopped = false;
    CHECK(r.run("asm 0x40 byte 1").error.find("running") != std::string::npos);
    r.stopped = true;
    const std::uint8_t rom = r.at(0xEF + 1);
    const MiniAsmReply refused = r.run("asm 0xEF byte 1; byte 2");   // EF RAM, F0 ROM
    CHECK(refused.error.find("00F0 can't be written") != std::string::npos);
    CHECK_EQ(r.at(0xF0), rom);
    CHECK_EQ(int(r.at(0xEF)), 0);   // nothing written
    CHECK(r.run("asm TWO+0x40 byte 9").error.empty());
    CHECK_EQ(int(r.at(0x42)), 9);

    CHECK(r.run("asm 0x30").lines.front().rfind("Assembling at 0030", 0) == 0);
    CHECK(r.asmr->inBlock());
    CHECK(r.run("lp: byte 5").error.empty());
    const MiniAsmReply bad = r.run("frob");
    CHECK(bad.error.find("The block goes on at 0031") != std::string::npos);
    CHECK(bad.diagnostics.find("frob") != std::string::npos);
    CHECK(r.run("byte 6").error.empty());
    const MiniAsmReply end = r.run(".");
    CHECK(!end.lines.empty() && end.lines.front() == "End of the block at 0032.");
    CHECK(!r.asmr->inBlock());
    CHECK_EQ(int(r.at(0x30)), 5);
    CHECK_EQ(int(r.at(0x31)), 6);
    CHECK(r.symbols.count("lp") && r.symbols["lp"] == 0x30);
    CHECK(r.run("asm 0x44 byte lp").error.empty());
    CHECK_EQ(int(r.at(0x44)), 0x30);

    const MiniAsmReply u = r.run("asm undo");
    CHECK(u.undone.size() == 1 && u.undone[0].address == 0x44);
    const MiniAsmReply all = r.run("asm undo all");
    CHECK_EQ(all.undone.size(), std::size_t(3));   // 0031, 0030 (lp), 0042
    CHECK(all.undone.size() == 3 && all.undone[1].labels.size() == 1 && all.undone[2].address == 0x42);
    CHECK_EQ(int(r.at(0x30)), 0);
    CHECK_EQ(int(r.at(0x42)), 0);
    CHECK(r.run("asm undo").error == "Nothing to undo.");
    // Records go with forget() and where another write went.
    r.run("asm 0x40 byte 1");
    r.asmr->forgetOverlapping(0, 0, 0x40, 0x40);
    CHECK(r.run("asm undo").error == "Nothing to undo.");
}

// A write over a listing line's bytes makes that line stale (no lookup, no
// breakpoint address), the rest of the binding stays; undone, it is back.
TEST(source_map_lines_written_over_go_stale) {
    Listing l;
    l.files = {"/p.asm"};
    l.lines = {{0x40, {1, 2}, 0, 1}, {0x42, {3}, 0, 2}, {0x43, {4}, 0, 3}};
    SourceMap map;
    const int id = map.addLoaded(1, l, {}, 0x40, 0x43, "p");
    SourceLocation loc;
    CHECK(map.lookup(1, 0x42, {}, &loc) && loc.line == 2);
    const auto marked = map.markWritten(1, 0x41, 0x42, {});
    CHECK_EQ(marked.size(), std::size_t(2));
    CHECK(!map.lookup(1, 0x40, {}, &loc));
    CHECK(!map.lookup(1, 0x42, {}, &loc));
    CHECK(map.lookup(1, 0x43, {}, &loc) && loc.line == 3);
    int resolved = 0;
    CHECK(map.addressesFor("/p.asm", 1, &resolved).size() == 1 && resolved == 3);
    CHECK_EQ(map.verify(id, {}, [](int, std::uint16_t, std::uint8_t* v) { *v = 4; return true; }), 0);
    CHECK(!map.binding(id)->stale);
    map.unmarkWritten(marked);
    CHECK(map.lookup(1, 0x42, {}, &loc) && loc.line == 2);
}

namespace {

// A target that counts its stores: 00-7F memory, 80-8F a device's
// registers, 90-9F unknown, the rest ROM.
struct Counting final : calcu::machine::Debugging, calcu::machine::DebugTarget {
    calcu::machine::TargetInfo i;
    std::uint8_t mem[256] = {};
    int stores = 0;
    Counting() {
        i.name = DebugTargetId{"test-cpu"};
        calcu::machine::SpaceInfo s;
        s.name = "memory";
        s.size = 256;
        s.cellBits = 8;
        i.spaces = {s};
    }
    std::size_t targetCount() const override { return 1; }
    calcu::machine::DebugTarget& target(std::size_t) override { return *this; }
    const calcu::machine::DebugTarget& target(std::size_t) const override { return *this; }
    std::size_t current() const override { return 0; }
    void setChecks(const calcu::machine::Checks&) override {}
    std::optional<calcu::machine::DebugStop> takeStop() override { return std::nullopt; }
    void passOnce(std::size_t) override {}
    const calcu::machine::TargetInfo& info() const override { return i; }
    std::uint64_t nextAddress() const override { return 0; }
    std::uint64_t readRegister(std::size_t) const override { return 0; }
    bool writeRegister(std::size_t, std::uint64_t) override { return false; }
    calcu::machine::CellRead peek(std::size_t, std::uint64_t a, calcu::machine::BankSelect) const override {
        return {calcu::machine::CellRead::Value, mem[a & 0xFF]};
    }
    bool poke(std::size_t, std::uint64_t a, std::uint64_t v, calcu::machine::BankSelect) override {
        ++stores;
        if (a >= 0x80 && a < 0x90) return true;   // a device takes it, with its effects
        if (a >= 0x90) return false;
        mem[a] = static_cast<std::uint8_t>(v);
        return true;
    }
    calcu::machine::CellKind cellKind(std::size_t, std::uint64_t a, calcu::machine::BankSelect) const override {
        using calcu::machine::CellKind;
        return a < 0x80 ? CellKind::Memory : a < 0x90 ? CellKind::Device : a < 0xA0 ? CellKind::Unknown : CellKind::Fixed;
    }
    std::uint64_t retired() const override { return 0; }
    void setBreakpoints(std::vector<std::uint64_t>) override {}
};

} // namespace

// The check before a write stores nothing: a refused asm (I/O, a cell of
// unknown kind, ROM) leaves the target without a single store; a write and
// its undo store each byte once.
TEST(mini_asm_refusal_stores_nothing) {
    Counting cpu;
    FakeAsm fake;
    MiniAsmSetup setup;
    setup.cpus = {{"test", DebugTargetId{"test-cpu"}}};
    setup.assemble = [&fake](const calcu::machine::ModelId&, const std::string& p, const AsmRead& r) { return fake(p, r); };
    MiniAssembler m(&setup);
    MiniAsmContext c;
    c.debugging = &cpu;
    c.stopped = true;
    const MiniAsmReply io = m.run("asm 0x7F byte 1; byte 2", c);
    CHECK(io.error.find("0080 is I/O") != std::string::npos);
    CHECK_EQ(cpu.stores, 0);
    CHECK(m.run("asm 0x90 byte 1", c).error.find("not known without writing") != std::string::npos);
    CHECK(m.run("asm 0xA0 byte 1", c).error.find("can't be written") != std::string::npos);
    CHECK_EQ(cpu.stores, 0);
    CHECK(m.run("asm 0x10 byte 1; byte 2", c).error.empty());
    CHECK_EQ(cpu.stores, 2);
    CHECK(m.run("asm undo", c).error.empty());
    CHECK_EQ(cpu.stores, 4);
    CHECK_EQ(int(cpu.mem[0x10]), 0);
}

