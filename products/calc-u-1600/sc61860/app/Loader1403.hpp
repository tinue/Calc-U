#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "machine/Machine.hpp"
#include "opening/ProgramLoader.hpp"

// ── The SC61860 models' program loader ──────────────────────────────────────
//
// The library's program loading (opening/ProgramLoader: the file kinds of
// `open`, the session's `program-kind`, `code-plan`, `load-basic`,
// `load-code`, the preset section `program:`) over the core's
// loader (core/Program/). What a file opens as, by its name and content:
//   - machine code with a header (a CSAVE M tape image or a disk file with
//     the CE-140F's) under any name, and `.bin`: machine-code-program;
//   - tokenized BASIC with a header (a CSAVE tape image or a disk file)
//     under any name, and `.bas`, `.tap`, `.img`: basic-program;
//   - any other name: neither.
// A `.tap` holds one program. Machine code without a header needs its
// address, typed as hex (E030, &E030, $E030, 0xE030); code with a
// header goes to its own. Loaded code is not started; the reply says how to
// keep BASIC off it and start it (program::codeAdvice), and names the CALL
// that does when the header has a start address.

namespace c1403 {

class Loader1403 final : public calcu::opening::ProgramLoader {
public:
    Capabilities capabilities() const override { return {}; }
    calcu::opening::ProgramKind kindOf(const calcu::opening::ProgramBytes&, std::string_view name) const override;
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

// The BASIC program in `m` as listing lines (the harness's
// `list-basic` and `c1403 save-basic`), or nullopt and *error.
std::optional<std::vector<std::string>> listProgram(calcu::machine::Machine& m, std::string* error);

} // namespace c1403
