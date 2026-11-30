#pragma once
#include "opening/ProgramLoader.hpp"
#include "presets/Vocabulary.hpp"
#include <string>

// The preset section `program:` of a product with a program loader
// (preset.md §4.1): a program file or the lines of a BASIC listing, carried
// out by the product's loader.
//
//   program:
//     file: <path>        a program file (a container: its first program)
//     text: |             the lines of a listing, typed in
//     typed: true         file: a listing typed in instead of loaded
//     address: <number>   file: where machine code goes (0 to &FFFF)
//     length: <number>    file: how many bytes of machine code
//
// Exactly one of file: and text:. text: and typed: only where the loader
// types in, length: only where it takes a length (its Capabilities); the
// fields it does not take are no fields of the section. The file is read
// and told when the preset is read, so every error has its line. The item
// waits for idle (After::Idle) and needs a running machine; machine code
// whose file names where to start is started by its starting command.

namespace calcu::opening {

void addProgramSection(presets::Vocabulary&, ProgramLoader&);

// The lines of a listing as the section types them: empty lines and lines
// that start with `#` left out, the rest as it is, each ended by a newline.
std::string programLines(const std::string& block);

} // namespace calcu::opening
