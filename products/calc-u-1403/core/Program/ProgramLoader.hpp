#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "Program/ProgramFile.hpp"
#include "Program/ProgramMemory.hpp"

// ── Loading a program into a PC-1403, PC-1403H, PC-1401 or PC-1402 ─────
//
// Written straight into the RAM, as the ROM leaves it when the lines are
// typed, at the addresses of the machine's SystemRam (PC-1403-Ref
// PC-140x/PC-140x-System-RAM.md; PC-1403 addresses in brackets):
//   - BASIC: at the start pointer (FF01) the FF start marker, the lines,
//     the FF end marker; the end pointer (FF03) points at the end marker,
//     MERGE's pointer (FF05, PC-1403 only) at the start. The variables stay
//     where they are; a program that would reach them (FF07) is refused.
//     The PC-1403's copies of the pointers at RAM base + 6 are the ROM's:
//     it writes them when it powers down.
//   - A tape image with a password (ID 71): the password as PASS stores
//     it, F5 and its characters (00 after them) (FF09), the flag bit 5 set
//     (FF14). A program without one clears both.
//   - Machine code: its bytes at its address, all in RAM or refused.
// Nothing is written when a load is refused.

namespace c1403::program {

struct Loaded {
    bool ok = false;
    std::string refusal;   // set when ok == false
    std::uint16_t start = 0, end = 0;   // BASIC: the markers; code: first and last byte
    std::optional<std::uint16_t> entry;   // code: where the file's header says it starts
};

// `a` the way messages show an address: "&E030".
std::string hex(std::uint32_t a);

// The program lines (ProgramFile::payload of Wanted::Basic) into the BASIC
// area; `password` from a tape image with one.
Loaded loadBasic(ProgramMemory&, const std::vector<std::uint8_t>& lines, const std::optional<std::string>& password);

// Why machine code of `size` bytes cannot go to `address` (not all in
// RAM, none), or "" when it can; loadCode refuses with the same sentence.
std::string codeRefusal(const ProgramMemory&, std::uint16_t address, std::size_t size);

// Machine code at `address`.
Loaded loadCode(ProgramMemory&, std::uint16_t address, const std::vector<std::uint8_t>& code);

// How to keep BASIC off code loaded at [start, end] and how to start it
// (PC-1403-Ref PC-140x/PC-140x-BASIC.md, reserving room for machine code;
// PC-140x/PC-140x-System-RAM.md): BASIC lives from the start pointer up
// to the variables; POKE moves the start pointer behind the code in RUN
// mode, NEW in PRO mode then sets up the empty program there. On the
// PC-1403 RAM base + 00..2F holds the ROM's copies of its system
// variables, which nothing keeps code safe in. Read from the pointers as
// they are now. `entry`: where the file's header says the code starts.
struct CodeAdvice {
    std::string newCommand;    // the POKE, "" when there is none to give
    std::string newNote;
    std::string callCommand;   // CALL &entry, without one &start
    std::string callNote;
};
CodeAdvice codeAdvice(const ProgramMemory&, std::uint16_t start, std::uint16_t end,
                      std::optional<std::uint16_t> entry = std::nullopt);

// Where code goes: the chosen address, else the header's own, else none.
std::optional<std::uint16_t> codeAddress(const ProgramFile&, std::optional<std::uint16_t> chosen);

// A file as `wanted`: BASIC of any kind ProgramFile reads; code from a
// file with a header at its load address, or headerless code at `address`
// (required for it; it also overrides a header's own, whose start address
// stays).
Loaded loadFile(ProgramMemory&, const std::vector<std::uint8_t>& bytes, Wanted wanted,
                std::optional<std::uint16_t> address = std::nullopt);

// The program area from the start pointer to the end pointer, both FF
// markers included; empty if the pointers do not frame one.
std::vector<std::uint8_t> programArea(const ProgramMemory&);

}  // namespace c1403::program
