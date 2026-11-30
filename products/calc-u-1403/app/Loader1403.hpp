#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "machine/Machine.hpp"
#include "opening/ProgramLoader.hpp"

// ── Calc-U-1403's program loader ────────────────────────────────────────
//
// The library's program loading (opening/ProgramLoader: the file kinds of
// `open`, the session's `program-kind`, `code-plan`, `load-basic`,
// `type-basic`, `load-code`, the preset section `program:`) over the core's
// loader (core/Program/). What a file opens as, by its name and content:
//   - `.bin`, and a CSAVE M tape image (by its header) of any of the names
//     below: machine-code-program;
//   - `.bas`, `.tap`, `.img`: basic-program;
//   - any other name: neither.
// A `.tap` holds one program. Machine code without a header needs its
// address, typed as hex (E030, &E030, $E030, 0xE030); a CSAVE M image goes
// to its own. Loaded code is not started; the reply says how to keep BASIC
// off it and start it (program::codeAdvice). A listing is typed in line by
// line, each of at most 79 characters, in PRO mode only: the
// PRO bit of the status segments (303D bit 4, PC-1403-Ref
// PC-140x/PC-140x-Display.md) is the mode; the loader never switches it.

namespace c1403 {

class Loader1403 final : public calcu::opening::ProgramLoader {
public:
    Capabilities capabilities() const override { return {true, false}; }
    calcu::opening::ProgramKind kindOf(const calcu::opening::ProgramBytes&, std::string_view name) const override;
    calcu::opening::ProgramKindReply describe(const calcu::opening::ProgramBytes&, std::string_view name) const override;
    std::variant<calcu::opening::ProgramBytes, std::string> image(const calcu::opening::ProgramBytes&,
                                                                  int file) const override;
    calcu::opening::ProgramClass classify(const calcu::opening::ProgramBytes&) const override;
    std::string loadBasic(calcu::machine::Machine&, const calcu::opening::ProgramBytes& image,
                          calcu::applog::AppLog&) override;
    calcu::sessions::Task<calcu::opening::TypedIn> typeIn(calcu::sessions::OperationContext&,
                                                          calcu::typing::TypingEngine&, calcu::machine::Machine&,
                                                          std::string listing) override;
    std::variant<calcu::opening::CodeChoice, std::string> codeChoice(const calcu::sessions::Value& args) const override;
    calcu::opening::CodePlanReply planCode(calcu::machine::Machine&, const calcu::opening::ProgramBytes& image,
                                           const calcu::opening::CodeChoice&) override;
    std::variant<calcu::opening::CodeLoaded, std::string> loadCode(calcu::machine::Machine&,
                                                                   const calcu::opening::ProgramBytes& image,
                                                                   const calcu::opening::CodeChoice&) override;
};

// The BASIC program in `m` as listing lines (the harness's `c1403
// list-basic` and `save-basic`), or nullopt and *error.
std::optional<std::vector<std::string>> listProgram(calcu::machine::Machine& m, std::string* error);

} // namespace c1403
