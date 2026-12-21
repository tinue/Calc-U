#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "Program/ProgramMemory.hpp"
#include "sharpdx/SharpDx.hpp"

// ── What a PC-1403, PC-1401 or PC-1360 program file holds ──────────────
//
// The one place that asks libsharpdx (vendor/sharpdx) what a file is, for
// a machine's BASIC (BasicDialect: the PC-1403's, the PC-1401's, the
// PC-1360's):
//   - a BASIC listing (.bas): tokenized by the ROM's rules into the lines
//     the machine stores when they are typed;
//   - a tape image (.tap, the bytes of a CSAVE or CSAVE M file with its
//     checksums; the PC-1401 writes the PC-1403's): BASIC (ID 70, 71 with a
//     password; the PC-1360's 72, 73) or machine code (ID 76, the same on
//     every model, with its load address);
//   - a disk file (.ce140f.bin, the CE-140F's 16-byte header): machine code
//     with its load address and, if SAVE M gave one, its start address. It
//     is taken on every model, one without a drive too;
//   - headerless bytes: a bare program image (.img) when the loader wants
//     BASIC, machine code when it wants code (its address given by hand).
// A headerless file carries no machine: its line format is the one of the
// PC-1500 and the other new-series Sharps, so libsharpdx reports `raw` and
// the loader decides.

namespace c1403::program {

enum class Kind {
    Empty,
    Listing,     // an ASCII BASIC listing
    TapeBasic,   // a CSAVE tape image (ID 70 / 71, the PC-1360's 72 / 73)
    Code,        // machine code with a header: a CSAVE M tape image (ID 76) or a disk file
    Headerless,  // anything else binary
    Other,       // text, a PC-1500/PC-1600 file, a WAV, ...
};

using sharpdx::Wanted;

struct ProgramFile {
    Kind kind = Kind::Empty;
    std::string token;   // sde_file_info's kind token, for messages
    // Why the file cannot be loaded as it is wanted; empty: it can.
    std::string refusal;
    bool damaged = false;   // a header's checksum, length or lines do not hold
    // Wanted::Basic: the program lines, without the FF start and end
    // markers ([line hi][line lo][length][body][0D]…). Wanted::Code: the code.
    std::vector<std::uint8_t> payload;
    std::string name;                 // a tape image's file name; may be empty
    bool hasPassword = false;         // ID 71, 73
    std::string password;             // ID 71, 73: up to 7 characters
    std::uint16_t loadAddress = 0;    // Code: where it goes
    std::optional<std::uint16_t> entry;   // Code: where the header says it starts
};

// `bytes` as a loader for `basic`'s machine that wants `wanted` takes them.
ProgramFile read(const std::vector<std::uint8_t>& bytes, Wanted wanted, const BasicDialect& basic);

// A CSAVE tape image (ID 70, the PC-1360's 72) of `listingText` under
// `name` (up to 7 characters), or empty and *error.
std::vector<std::uint8_t> tapeImage(const std::string& listingText, const std::string& name, std::string* error,
                                    const BasicDialect& basic);

}  // namespace c1403::program
