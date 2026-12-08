#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "debugger/Listing.hpp"

// ── cuasm's debug info (calcu-asm-debug) ─────────────────────────────────
//
// The `.dbg.json` that `cuasm --debug` writes beside a program, the one
// listing format of every product (listingFormats()):
//
//   {"format": "calcu-asm-debug", "version": 1, "cpu": "sc61860",
//    "sources": [{"id": 0, "path": "COUNT.asm", …}],
//    "outputs": [{"bank": null, "file": "COUNT.bin", "start": 32816, "size": 52, …}],
//    "lines_fields": ["output", "run_addr", "len", "source", "line", "col"],
//    "lines": [[0, 32816, 1, 0, 18, 9], …],
//    "phases": [{"output": 0, "load": 34900, "run": 31488, "size": 40}],
//    "symbols": [{"name": "START", "value": 32816, "kind": "label", …}, …]}
//
// Every line names its file and line, so no source is read to place it.
// The file carries no bytes: a line's bytes come from its output's plain
// file (`outputs[].file`), at the line's load address (its run address
// unless a phase moves it). Paths are relative to the `.dbg.json`'s
// directory. Symbols outside 0..FFFF (constants) are left out.

namespace calcu::sessions {
class Value;
}

namespace calcu::debugger {

bool detectCuasm(const std::vector<std::string>& text);
bool parseCuasm(const ListingInput& in, Listing* out, std::string* error);
/// The symbols of 0..FFFF alone: the outputs are not read (the harness's
/// `symbols`, which may get only the file's bytes).
bool cuasmSymbols(const std::vector<std::string>& text, std::map<std::string, std::uint16_t>* out, std::string* error);

/// A program as a record gives it: the listing, each output with its bytes,
/// and the labels with where they are defined (for edit and continue).
struct CuasmProgram {
    struct Output {
        std::uint32_t start = 0;
        std::vector<std::uint8_t> bytes;
        std::string bank;   // "" for none
    };
    struct Label {
        std::string name;
        std::uint16_t value = 0;
        int file = 0;       // index into listing.files
        int line = 0;       // 1-based; 0: unknown
    };
    Listing listing;
    std::vector<Output> outputs;
    std::vector<Label> labels;   // kinds label and local, values 0..FFFF
};

/// A record that came in a request (DAP `debugInfo`), not from a file: an
/// object of the same form, each output's bytes in `data` (base64; `file`
/// is not read), its paths relative to `dir` (absolute).
bool readCuasmRecord(const calcu::sessions::Value& record, const std::string& dir, CuasmProgram* out,
                     std::string* error);

/// A record whose outputs' plain files were never written, their bytes
/// given here instead (`bytes[i]` those of `outputs[i]`): a ROM source's
/// `.dbg.json`, whose one output is the dump (debugger/RomSource).
bool readCuasmRecord(const calcu::sessions::Value& record, const std::string& dir,
                     const std::vector<std::vector<std::uint8_t>>& bytes, CuasmProgram* out, std::string* error);

/// The entry for a ListingFormats.
inline constexpr ListingFormat kCuasmListing{"cuasm", detectCuasm, parseCuasm, cuasmSymbols};

/// The listing formats every product reads: cuasm's debug info.
const ListingFormats& listingFormats();

} // namespace calcu::debugger
