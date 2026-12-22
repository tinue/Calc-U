#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "debugger/AttachKeys.hpp"
#include "debugger/Expression.hpp"
#include "debugger/Qualifier.hpp"
#include "machine/DebugTarget.hpp"
#include "machine/Ids.hpp"

// ── The mini-assembler of the debug console ──────────────────────────────
//
// `asm ADDR insn[; insn…]` assembles the lines at ADDR and writes them at
// once; `asm ADDR` alone starts a block, each following line assembled and
// written at the next address until an empty line or `.`; `asm undo [all]`
// takes writes back (docs/DAP.md, Debug Console commands). The DAP's
// `evaluate` in the console and the harness's `asm` run it, each with its
// own records and its own symbols.
//
// The source is made in memory: `.cpu`, the session's symbols as
// `NAME = 0x…`, `.org ADDR`, the lines; the product's assembler (cuasm,
// formats "bin", no debug info) gives one plain file. A symbol cuasm refuses
// as a name (a register, a reserved word) is left out, not an error.
//
// A write (and an undo) goes ahead only where the target says, without
// writing, that every cell is memory (DebugTarget::cellKind): ROM, no
// memory and I/O are refused before anything is stored, so a refused `asm`
// touches no device.

namespace calcu::debugger {

// The product's assembler: the source at `path` (absolute), read through
// `read`, assembled for the model into its plain file ("bin"), without
// debug info.
struct AsmFile {
    std::string path;
    std::vector<std::uint8_t> bytes;
};
struct AsmDiagnostic {
    std::string severity;   // "error", "warning"
    std::string file;       // absolute; empty: about the whole run
    int line = 0;           // 1-based; 0: none
};
struct AsmAnswer {
    bool ok = false;
    std::string rendered;   // the diagnostics as the `cuasm` program prints them
    std::vector<AsmDiagnostic> diagnostics;
    std::vector<AsmFile> files;
};
using AsmRead = std::function<std::optional<std::vector<std::uint8_t>>(const std::string& path)>;
// nullopt: the product has no assembler.
using Assembler = std::function<std::optional<AsmAnswer>(const calcu::machine::ModelId&, const std::string& path, const AsmRead& read)>;

// What a product gives the mini-assembler.
struct MiniAsmSetup {
    // cuasm's `.cpu` of each debug target ("z80" for the SC7852); a target
    // not named has no mini-assembler.
    std::vector<std::pair<std::string, calcu::machine::DebugTargetId>> cpus;
    // A `cpu=` that stands for another `.cpu` of the same target:
    // {"z80u", "z80"}.
    std::vector<std::pair<std::string, std::string>> variants;
    // The qualifier fields ADDR takes (`bank=`, `me=`, …): the qualifier keys
    // of a listing (Tables::listing), by model; unset: none.
    attach::TablesOf keys;
    // Set by the library parts from the product's program loader; none: no
    // mini-assembler.
    Assembler assemble;
};

// Where the mini-assembler runs, given anew for each line.
struct MiniAsmContext {
    calcu::machine::Debugging* debugging = nullptr;
    calcu::machine::ModelId model;   // the machine's
    std::size_t target = 0;       // the target of the thread (the DAP: the frame's)
    bool anyTarget = false;       // cpu= may name another target (the harness)
    bool stopped = false;         // writes only while the machine is stopped
    // ADDR's context on a target: its registers, the session's symbols.
    std::function<ExpressionContext(std::size_t target)> expressions;
    // The session's symbols for code of `target` at `address` under
    // `written` (the write's qualifier; empty: as the banks are now), each
    // given to `each`.
    using Each = std::function<void(const std::string& name, std::uint16_t value)>;
    std::function<void(std::size_t target, std::uint16_t address, const Qualifier& written, const Each& each)> symbols;
    // A name for an address in the instructions printed; unset: none.
    std::function<std::string(std::size_t target, std::uint16_t address)> name;
};

// One write (or a block line's labels alone).
struct MiniAsmWrite {
    int record = 0;
    std::size_t target = 0;
    std::size_t space = 0;
    bool codeSpace = true;            // `space` is the target's code space
    calcu::machine::BankSelect bank;
    Qualifier key;                    // the qualifier ADDR was given
    std::uint16_t address = 0;
    std::size_t count = 0;
    std::vector<std::pair<std::string, std::uint16_t>> labels;   // a block line's labels
};

struct MiniAsmReply {
    std::string error;                 // refused (nothing written), or the line did not assemble
    std::string diagnostics;           // cuasm's, when the line did not assemble
    std::string warnings;              // cuasm's warnings of a line that did
    std::vector<std::string> lines;    // what it prints
    std::optional<MiniAsmWrite> written;
    std::vector<MiniAsmWrite> undone;  // newest first
};

class MiniAssembler {
public:
    explicit MiniAssembler(const MiniAsmSetup* setup) : setup_(setup) {}

    // Whether `line` is a command of its (its first word `asm`).
    static bool isCommand(std::string_view line);
    bool inBlock() const { return block_.has_value(); }
    // A command line (`asm …`), or a line of the block that runs.
    MiniAsmReply run(const std::string& line, const MiniAsmContext&);
    // Records and a block go (a launch, a reset, a new machine).
    void forget();
    // Records whose write overlaps [lo, hi] of the space of `target` go
    // (another write went there).
    void forgetOverlapping(std::size_t target, std::size_t space, std::uint16_t lo, std::uint16_t hi);

private:
    struct Place {
        std::size_t target = 0;
        std::string cpu;
        Qualifier key;
        calcu::machine::WriteSelect select;
        std::uint16_t address = 0;
    };
    struct Record {
        MiniAsmWrite write;
        std::vector<std::uint8_t> before;
    };
    MiniAsmReply command(const std::string& args, const MiniAsmContext&);
    MiniAsmReply undo(bool all, const MiniAsmContext&);
    MiniAsmReply blockLine(const std::string& line, const MiniAsmContext&);
    // Assembles `lines` at the place and writes them; the labels with the
    // record when `labels`.
    MiniAsmReply put(const Place&, const std::vector<std::string>& lines, bool labels, const MiniAsmContext&);

    const MiniAsmSetup* setup_;
    std::vector<Record> records_;
    std::optional<Place> block_;
    int nextRecord_ = 1;
    int nextSource_ = 1;
    std::map<std::string, std::set<std::string>> refused_;   // per `.cpu`: names cuasm refused as symbols
};

} // namespace calcu::debugger
