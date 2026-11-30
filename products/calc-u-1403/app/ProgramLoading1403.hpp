#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Program/ProgramFile.hpp"
#include "machine/Machine.hpp"
#include "opening/FileKind.hpp"
#include "presets/Vocabulary.hpp"

// Calc-U-1403's program loading above the core (core/Program/): the
// preset section `program:` (preset.md §4.1 [1403]), the file kinds the
// harness's `open` loads at once, and the program area as a listing.

namespace c1403 {

// What a loader wants of a file named `name` (lower case): code for .bin,
// BASIC for everything else (.bas, .tap, .img); a CSAVE M tape image is code
// by its header, whatever its name.
program::Wanted wantedFor(const std::vector<std::uint8_t>& bytes, std::string_view lowerName);

// Loads `bytes` into `m`; the refusal sentence, or "" when it is loaded.
// Headerless code needs `address`. `summary` (may be null) gets what was
// loaded where ("BASIC &8030-&8040", "code &E030-&E03F").
std::string loadProgram(calcu::machine::Machine& m, const std::vector<std::uint8_t>& bytes, program::Wanted wanted,
                        std::optional<std::uint16_t> address, std::string* summary = nullptr);

// The BASIC program in `m` as listing lines, or nullopt and *error.
std::optional<std::vector<std::string>> listProgram(calcu::machine::Machine& m, std::string* error);

// The section `program:`.
void addProgramSection(calcu::presets::Vocabulary&);

// The harness's file kinds: basic-program, machine-code-program (by
// wantedFor). Every way loads at once; headerless code is refused, it
// needs an address (a preset's `program: address:`).
class ProgramFileKind1403 final : public calcu::opening::FileKind {
public:
    explicit ProgramFileKind1403(program::Wanted w) : wanted_(w) {}
    std::string_view name() const override;
    bool takesName(std::string_view lowerName) const override;
    bool takes(const calcu::opening::OpenedFile&) const override;
    calcu::sessions::CommandOutcome open(const calcu::opening::OpenedFile&, calcu::opening::Way,
                                         calcu::sessions::SessionContext&) override;

private:
    program::Wanted wanted_;
};

} // namespace c1403
