#pragma once
#include <cstdint>
#include <string>
#include <vector>

// ── What a PC-1403 program file holds ──────────────────────────────────
//
// The one place that asks libsharpdx (vendor/sharpdx) what a file is, for
// the PC-1403 (SDE_DEVICE_PC1403):
//   - a BASIC listing (.bas): tokenized by the ROM's rules into the lines
//     the PC-1403 stores when they are typed;
//   - a tape image (.tap, the bytes of a CSAVE or CSAVE M file with its
//     checksums): BASIC (ID 70, 71 with a password) or machine code (ID 76,
//     with its start address);
//   - headerless bytes: a bare program image (.img) when the loader wants
//     BASIC, machine code when it wants code (its address given by hand).
// A headerless file carries no machine: its line format is the one of the
// PC-1500 and the other new-series Sharps, so libsharpdx reports `raw` and
// the loader decides.

namespace c1403::program {

enum class Kind {
    Empty,
    Listing,     // an ASCII BASIC listing
    TapeBasic,   // a CSAVE tape image (ID 70 / 71)
    TapeCode,    // a CSAVE M tape image (ID 76)
    Headerless,  // anything else binary
    Other,       // text, a PC-1500/PC-1600 file, a WAV, ...
};

// What a loader wants of a file.
enum class Wanted { Basic, Code };

struct ProgramFile {
    Kind kind = Kind::Empty;
    std::string token;   // sde_file_info's kind token, for messages
    // Why the file cannot be loaded as it is wanted; empty: it can.
    std::string refusal;
    bool damaged = false;   // a tape image whose checksum, length or lines do not hold
    // Wanted::Basic: the program lines, without the FF start and end
    // markers ([line hi][line lo][length][body][0D]…). Wanted::Code: the code.
    std::vector<std::uint8_t> payload;
    std::string name;                 // a tape image's file name; may be empty
    bool hasPassword = false;         // ID 71
    std::string password;             // ID 71: up to 7 characters
    std::uint16_t startAddress = 0;   // TapeCode: where the code goes
};

// `bytes` as a loader that wants `wanted` takes them.
ProgramFile read(const std::vector<std::uint8_t>& bytes, Wanted wanted);

// What a file of libsharpdx's kind token holds, in words ("plain text",
// "a cassette recording"); the token itself when it has none.
std::string holds(const std::string& token);

// The lines of a program area, with or without its FF markers, as a
// listing (LF-separated lines, the de-tokenizer's), or nullopt and *error.
struct Listing {
    bool ok = false;
    std::vector<std::string> lines;
    std::string error;   // set when ok == false
};
Listing listing(const std::vector<std::uint8_t>& programArea);

// A CSAVE tape image (ID 70) of `listingText` under `name` (up to 7
// characters), or empty and *error.
std::vector<std::uint8_t> tapeImage(const std::string& listingText, const std::string& name, std::string* error);

}  // namespace c1403::program
