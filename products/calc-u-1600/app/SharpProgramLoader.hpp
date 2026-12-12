#pragma once
#include <string_view>
#include <variant>

#include "opening/ProgramLoader.hpp"

// ── Calc-U-1600's program loader ────────────────────────────────────────
//
// The library's program loading (opening/ProgramLoader: the file kinds, the
// session's `program-kind`, `code-plan`, `load-basic`, `load-code`, the
// preset section `program:`) over the loaders of the core
// (core/Loaders.hpp). What a file opens as, by the
// loaders' one classifier (programfile::classify, core/ProgramFile.hpp):
//   - a BASIC listing or tokenized BASIC: basic-program;
//   - machine code behind a CE-158 or PC-1600 header: machine-code-program;
//   - headerless bytes the classifier takes for code, named `.bin` (any
//     case; `.rom` is no name of a machine-code file): machine code;
//   - a cassette WAV: the kind of its first readable file; a WAV without
//     one goes to BASIC, whose loader says why;
//   - empty, other: neither.
// A WAV's files are its programs (`file`, from 1). Machine code takes an
// address as typed (C000, &C000, $C000, 0xC000), a length, and for
// headerless code on a PC-1600 the processor (`cpu`: lh5803, z80); the
// plan names the MODE and the area, and code whose header names where to
// start is started by its CALL.

namespace cu1600 {

class SharpProgramLoader final : public calcu::opening::ProgramLoader {
public:
    Capabilities capabilities() const override { return {true, {{"cpu", "lh5803|z80"}}}; }
    calcu::opening::ProgramKind kindOf(const calcu::opening::ProgramBytes&, std::string_view name) const override;
    calcu::opening::ProgramKind kindOfChosen(const calcu::opening::ProgramBytes&, std::string_view name) const override;
    calcu::opening::ProgramKindReply describe(const calcu::opening::ProgramBytes&, std::string_view name) const override;
    std::variant<calcu::opening::ProgramBytes, std::string> image(const calcu::opening::ProgramBytes&,
                                                                  int file) const override;
    calcu::opening::ProgramClass classify(const calcu::opening::ProgramBytes&) const override;
    std::string loadBasic(calcu::machine::Machine&, const calcu::opening::ProgramBytes& image,
                          calcu::applog::AppLog&) override;
    std::variant<std::vector<std::string>, std::string> listBasic(calcu::machine::Machine&) const override;
    std::variant<calcu::opening::CodeChoice, std::string> codeChoice(const calcu::sessions::Value& args) const override;
    calcu::opening::CodePlanReply planCode(calcu::machine::Machine&, const calcu::opening::ProgramBytes& image,
                                           const calcu::opening::CodeChoice&) override;
    std::variant<calcu::opening::CodeLoaded, std::string> loadCode(calcu::machine::Machine&,
                                                                   const calcu::opening::ProgramBytes& image,
                                                                   const calcu::opening::CodeChoice&) override;
    std::optional<calcu::opening::Assembly> assemble(const std::string& path, std::string_view formats, bool debug,
                                                     const calcu::opening::SourceRead& read,
                                                     const calcu::opening::AssemblySettings& settings) const override;
};

} // namespace cu1600
