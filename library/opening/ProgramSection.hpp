#pragma once
#include "opening/ProgramLoader.hpp"
#include "presets/Vocabulary.hpp"
#include <string>

// The preset section `program:` of a product with a program loader
// (preset.md §4.1): a program file or a BASIC listing written in the
// preset, carried out by the product's loader.
//
//   program:
//     file: <path>        a program file (a container: its first program)
//     text: |             a BASIC listing, loaded as a listing file is
//     address: <number>   file: where machine code goes (0 to &FFFF)
//     length: <number>    file: how many bytes of machine code
//
// Exactly one of file: and text:. length: only where the loader takes a
// length (its Capabilities); otherwise it is no field of the section. The
// file or the text is read and told when the preset is read, so every
// error has its line. The item waits for idle (After::Idle) and needs a
// running machine; machine code whose file names where to start is
// started by its starting command.

namespace calcu::opening {

class ProgramPart;

// Machine code a preset loads shows in the INSPECTOR as Load Program…'s
// does (`shows`' showLoaded), with an assembly source's `.usage`; without
// `shows` (reading presets only) nowhere.
void addProgramSection(presets::Vocabulary&, ProgramLoaderOf, ProgramPart* shows);

// The lines of a text: listing as the section loads them: empty lines and
// lines that start with `#` left out, the rest as it is, each ended by a
// newline.
std::string programLines(const std::string& block);

} // namespace calcu::opening
