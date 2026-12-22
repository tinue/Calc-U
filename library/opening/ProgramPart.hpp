#pragma once
#include "opening/ProgramFileKind.hpp"
#include "opening/ProgramLoader.hpp"
#include "presets/ProductRules.hpp"
#include "sessions/Messages.hpp"
#include "sessions/SessionPart.hpp"
#include "typing/TypingPart.hpp"
#include <functional>
#include <string>
#include <vector>

// ProgramPart: a product's program loader in the app session, for a
// program file opened by File ▸ Load Program… or another way with a window
// (the topic `program-opened`, ProgramFileKind) and the harness. Stateless: each call carries the file's
// bytes (`bytes`), its name for the sentences (`name`) and, in a container
// of several programs, which one (`file`, from 1; the first without it).
//
//   program-kind  {bytes, name?} → ProgramKindReply          what a file is
//   code-plan     {bytes, file?, address?, length?, …} → CodePlanReply
//   load-basic    {bytes, name, file?}                       at once
//   load-code     {bytes, name, path?, file?, address?, length?, usage?, run?, wait?, …} → CodeLoadedReply
//                 at once (an assembly source `….asm`, at `path` where the
//                 host has it, as its loadable file); what was loaded and
//                 how to keep and start it also goes to the INSPECTOR
//                 (debugger::kInspectorTextTopic); with `run`, and a file that names where to
//                 start, an operation that types the starting command and
//                 waits until the machine is idle by the product's idle
//                 rule, as a preset's `program:` does
//
// `address` is the text the user typed; the loader reads it and the
// product's own arguments (ProgramLoader::codeChoice). Every call is refused
// while an operation runs. It needs only the session's machine, the
// typing part and the product's preset rules (for the idle rule).

namespace calcu::opening {

inline const sessions::RequestName kProgramKindRequest{"program-kind"};
inline const sessions::RequestName kCodePlanRequest{"code-plan"};
inline const sessions::CommandName kLoadBasicCommand{"load-basic"};
inline const sessions::CommandName kLoadCodeCommand{"load-code"};

class ProgramPart final : public sessions::SessionPart {
public:
    // `startModel`: whose loader answers before the first machine runs.
    ProgramPart(ProgramLoaderOf loader, std::function<machine::ModelId()> startModel, typing::TypingPart& typing,
                presets::ProductRules& rules);
    ProgramPart(const ProgramPart&) = delete;   // its file kinds point at its loaders
    ProgramPart& operator=(const ProgramPart&) = delete;

    // The file kinds, BASIC first, then machine code and assembly sources,
    // for the open part.
    std::vector<FileKind*> fileKinds() { return {&basicKind_, &codeKind_, &asmKind_}; }
    const ProgramLoaders& loaders() const { return loaders_; }

    // How long `load-code … run` waits for the machine to be idle, in
    // emulated seconds; tests set it shorter.
    void setIdleBound(double seconds) { idleBound_ = seconds; }

    void attach(sessions::SessionSetup&) override;

    // What loaded code says in the INSPECTOR, `usage` (the source's
    // `.usage` lines) over what the loader can only guess; its reply
    // carries the same, `started` where `run` starts it.
    void showLoaded(std::string_view name, CodeLoaded& code, bool run, std::vector<std::string> usage);
    // Empties the INSPECTOR's output: a preset built a new machine, and
    // what was loaded into the old one no longer holds.
    void clearInspector();

private:
    void showText(std::vector<std::string> lines, bool clear);   // to the INSPECTOR's output
    static sessions::Task<sessions::OperationResult> startOperation(ProgramPart* self, sessions::OperationContext& ctx,
                                                                    sessions::PayloadPtr loaded, std::string command,
                                                                    bool wait);

    ProgramLoaders loaders_;
    sessions::SessionContext* ctx_ = nullptr;
    typing::TypingPart& typing_;
    presets::ProductRules& rules_;
    ProgramFileKind basicKind_;
    ProgramFileKind codeKind_;
    AssemblySourceKind asmKind_;
    sessions::StreamTopic* inspectorText_ = nullptr;   // debugger::kInspectorTextTopic
    double idleBound_ = 3600;
};

} // namespace calcu::opening
