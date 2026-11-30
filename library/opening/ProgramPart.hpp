#pragma once
#include "opening/ProgramFileKind.hpp"
#include "opening/ProgramLoader.hpp"
#include "sessions/Messages.hpp"
#include "sessions/SessionPart.hpp"
#include "typing/TypingPart.hpp"
#include <string>
#include <vector>

// ProgramPart: a product's program loader in the app session, for the
// File menu's Load BASIC Program… and Load Machine Code…, a program file
// opened by a way with a window (the topic `program-opened`,
// ProgramFileKind) and the harness. Stateless: each call carries the file's
// bytes (`bytes`), its name for the sentences (`name`) and, in a container
// of several programs, which one (`file`, from 1; the first without it).
//
//   program-kind  {bytes, name?} → ProgramKindReply          what a file is
//   code-plan     {bytes, file?, address?, length?, …} → CodePlanReply
//   load-basic    {bytes, name, file?}                       at once
//   type-basic    {bytes, name}                              an operation; only where the loader types in
//   load-code     {bytes, name, file?, address?, length?, run?, …} → CodeLoadedReply
//                 at once; with `run`, and a file that names where to
//                 start, an operation that types the starting command and
//                 waits until the machine is idle
//
// `address` is the text the user typed; the loader reads it and the
// product's own arguments (ProgramLoader::codeChoice). Every call is refused
// while an operation runs. It needs only the session's machine and the
// typing part.

namespace calcu::opening {

inline const sessions::RequestName kProgramKindRequest{"program-kind"};
inline const sessions::RequestName kCodePlanRequest{"code-plan"};
inline const sessions::CommandName kLoadBasicCommand{"load-basic"};
inline const sessions::CommandName kTypeBasicCommand{"type-basic"};
inline const sessions::CommandName kLoadCodeCommand{"load-code"};

class ProgramPart final : public sessions::SessionPart {
public:
    ProgramPart(ProgramLoader& loader, typing::TypingPart& typing);

    // The two file kinds, BASIC first, for the open part.
    std::vector<FileKind*> fileKinds() { return {&basicKind_, &codeKind_}; }
    ProgramLoader& loader() { return loader_; }

    // How long `load-code … run` waits for the machine to be idle, in
    // emulated seconds; tests set it shorter.
    void setIdleBound(double seconds) { idleBound_ = seconds; }

    void attach(sessions::SessionSetup&) override;

private:
    static sessions::Task<sessions::OperationResult> typeOperation(ProgramPart* self, sessions::OperationContext& ctx,
                                                                   std::string listing, std::string name);
    static sessions::Task<sessions::OperationResult> startOperation(ProgramPart* self, sessions::OperationContext& ctx,
                                                                    sessions::PayloadPtr loaded, std::string command);

    ProgramLoader& loader_;
    typing::TypingPart& typing_;
    ProgramFileKind basicKind_;
    ProgramFileKind codeKind_;
    double idleBound_ = 3600;
};

} // namespace calcu::opening
