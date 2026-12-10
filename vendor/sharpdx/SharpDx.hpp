#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "sharpdx/sharpdx.h"

namespace calcu::opening {
struct Assembly;
struct AssemblySettings;
}

// ── libsharpdx's C++ face ──────────────────────────────────────────────
//
// What every product's program loader asks libsharpdx the same way: what a
// file is, a listing tokenized into the lines a machine stores and back,
// the words for a file of any kind, and the two refusals that do not depend
// on the machine. libsharpdx's buffers are freed here, and its errors come
// back as text. Which kinds a machine loads, and its other refusals, stay
// with the product. And cuasm's decoder (cuasm_decode), which the
// debuggers' disassembly is written with, and its assembler
// (cuasm_assemble), which loads an assembly source.

namespace sharpdx {

using Bytes = std::vector<std::uint8_t>;

// What a loader wants of a file.
enum class Wanted { Basic, Code };

// The bytes of a buffer libsharpdx handed out, which is freed.
Bytes take(std::uint8_t* out, std::size_t len);

// sde_last_error, or `fallback` when it says nothing.
std::string lastError(std::string_view fallback);

// sde_file_info of `bytes`; nullopt when libsharpdx cannot classify them.
std::optional<SdeFileInfo> fileInfo(const Bytes& bytes);

// A listing tokenized for `device`: the lines as the machine stores them
// (a `#SEGMENT` line as the bare FF of the program area); with `tapeName`
// (PC-1403), a tape image of them under that name.
struct Tokenized {
    bool ok = false;
    Bytes bytes;
    std::string error;   // set when ok == false
};
Tokenized tokenize(SdeDevice device, const Bytes& listing, const std::optional<std::string>& tapeName = std::nullopt);

// Program lines of `device`, with or without its FF markers, as listing
// lines (LF-separated).
struct Lines {
    bool ok = false;
    std::vector<std::string> lines;
    std::string error;   // set when ok == false
};
Lines detokenize(SdeDevice device, const Bytes& records);

// What a file of sde_file_info's kind token holds, in words ("plain text",
// "a PC-1600 file"); the token itself when it has none.
std::string words(std::string_view token);

// The refusals that do not depend on the machine.
inline constexpr const char* kEmptyFile = "The file is empty.";
// "This file holds <words>, not <machine> machine code." (or "… BASIC
// program."); `machine` empty: without the machine's name.
std::string holdsRefusal(std::string_view token, Wanted wanted, std::string_view machine);

// ── cuasm's decoder ──────────────────────────────────────────────────

// The CPUs cuasm decodes for the debuggers. Z80u is the Z80 with its
// undocumented instructions written as instructions (`.cpu z80u`).
enum class Cpu { Sc61860, Lh5801, Lh5803, Z80, Z80u };

// What an instruction does to the program counter (cuasm_flow).
enum class Flow : std::uint8_t {
    None,         // falls through
    Jump,         // unconditional, to `target`
    CondJump,     // a branch or loop, or falls through
    Call,         // pushes a return address, then transfers
    CondCall,     // a conditional call; the LH5801's vcr … vvs: `target` is the vector's address
    Vector,       // LH5801 vej/vmj: `target` is the vector's address (FFxx); the caller reads the handler there
    Return,
    CondReturn,
    Halt,         // stops until an interrupt
    Indirect,     // a transfer with no static target (jp (hl), stx p, dtc)
};

struct Instruction {
    std::string text;                    // cuasm syntax (Calc-U-Asm docs/syntax.md §12)
    std::uint8_t len = 1;                // 1 to 5 bytes
    Flow flow = Flow::None;
    std::optional<std::uint16_t> target; // a static target, or the vector's address
    bool undoc = false;                  // runs, but no manual lists it
    bool data = false;                   // `text` is `.db` of the bytes: it would not assemble to them
};

// A code byte at an address, without side effects.
using CodeFetch = std::function<std::uint8_t(std::uint16_t)>;
// The name of an address; "" for none.
using AddressName = std::function<std::string(std::uint16_t)>;

// The instruction at `address`: reads its bytes (at most 5) through
// `fetch`, names the words of its text through `name`. nullopt only when
// libsharpdx refuses (it was built without cuasm's decoder, or panicked).
std::optional<Instruction> decode(Cpu, std::uint16_t address, const CodeFetch& fetch, const AddressName& name = {});

// ── cuasm's assembler ────────────────────────────────────────────────
//
// cuasm_assemble's request and answer (Calc-U-Asm crates/cuasm/src/request.rs):
// the source assembled as the `cuasm` program would, nothing written; the
// files it would write come back as bytes.

struct AssembleRequest {
    std::string source;                     // absolute, `/` between its parts
    std::string formats;                    // "bin", "load", "bin,load"; empty: cuasm's default
    bool debug = false;                     // also the `.dbg.json`
    std::vector<std::string> includeDirs;   // absolute, searched after the including file's folder
    std::vector<std::string> defines;       // cuasm's -D: "NAME=value"
    std::string machine;                    // --machine ("pc1500a"); empty: the source's
    std::array<std::string, 3> mem;         // --mem, --mem1, --mem2 ("ce161", "none"); empty: the source's
};

// A file by its absolute path (`/` separators); nullopt: no such file.
using ReadFile = std::function<std::optional<Bytes>(const std::string& path)>;

struct Diagnostic {
    std::string severity;   // "error", "warning"
    std::string file;       // absolute; empty: about the whole run
    int line = 0, col = 0;  // 1-based; 0: none
    std::string message;
};

struct OutFile {
    std::string path;   // absolute: where cuasm would write it
    Bytes bytes;
};

struct Assembly {
    bool ok = false;
    int exit = 2;                          // the program's exit code: 0, 1 errors, 2 a bad request
    std::string error;                     // a bad request's message
    std::string rendered;                  // the diagnostics as the program prints them
    std::vector<Diagnostic> diagnostics;
    std::vector<std::string> sources;      // every file read, the source first
    std::vector<OutFile> files;            // what the program would write
    std::vector<std::string> usage;        // the source's `.usage` lines, values filled in
    std::vector<std::string> machines;     // the source's `.machine` names ("pc1500a"), in order
};

// Assembles through `read` (which must not throw into libsharpdx: an
// exception is taken as "no such file"). An answer libsharpdx gives that
// is not one is a bad request (`exit` 2, `error` says so).
Assembly assemble(const AssembleRequest&, const ReadFile& read);

// A program loader's assembler (opening::ProgramLoader::assemble, whose
// SourceRead is a ReadFile): the source at `path` into `formats`, with its
// debug info when `debug`, `settings` as cuasm's -D, --machine and --mem….
calcu::opening::Assembly assembleForLoader(const std::string& path, std::string_view formats, bool debug,
                                           const ReadFile& read, const calcu::opening::AssemblySettings& settings);

}  // namespace sharpdx
