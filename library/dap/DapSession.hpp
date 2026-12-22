#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "dap/DapBreakpoints.hpp"
#include "sessions/Json.hpp"
#include "dap/DapProduct.hpp"
#include "dap/DapStepping.hpp"
#include "dap/DapTargets.hpp"
#include "debugger/CuasmListing.hpp"
#include "debugger/MiniAsm.hpp"
#include "debugger/SourceMap.hpp"
#include "presets/ProductRules.hpp"
#include "sessions/Operation.hpp"
#include "sessions/SessionPart.hpp"
#include "startup/PresetLoader.hpp"
#include "startup/StartRom.hpp"

namespace calcu::debugger {
class DebuggerPart;
class RunControl;
} // namespace calcu::debugger
namespace calcu::typing {
class TypingPart;
}
namespace calcu::presets {
class PresetsPart;
class PresetBundle;
} // namespace calcu::presets
namespace calcu::startup {
class MachineControl;
}
namespace calcu::settings {
class SettingsFile;
}

// One DAP session: the client's requests on the library's debugger and
// the DAP's layer, the set-up as operations of the app session
// (DapSetup.cpp), and the events. On calcu::sessions::Value; what it does
// not know of the machines the product's DapProduct says.
//
// Identifiers handed to the client:
//   thread ids   the debug targets in the machine's order, from 1
//   frame ids    thread * 1000 + index: 0 = now, 1..20 = history
//   variables    frame id * 4 + 1 registers / 2 flags / 3 banks
//   memory refs  a number: the address in its low 16 bits, the thread
//                above them when it is not 1, 0x100000 for the space
//                after the code space (the LH580x's ME1)

namespace calcu::dap {

using sessions::Value;

// What the server reaches the machine through: the library's parts, the
// settings and the product's description, from the library's parts.
struct DapDeps {
    const DapProduct* product = nullptr;
    calcu::debugger::DebuggerPart* debugger = nullptr;
    calcu::typing::TypingPart* typing = nullptr;
    calcu::presets::PresetsPart* presets = nullptr;
    calcu::startup::MachineControl* control = nullptr;
    calcu::settings::SettingsFile* settings = nullptr;
    const calcu::presets::PresetBundle* bundle = nullptr;
};

// A program loaded with `debugInfo` (Build & Load, `<p>/apply`).
struct InMemoryProgram {
    int thread = 1;
    calcu::debugger::Qualifier key;
    int binding = 0;
    calcu::debugger::CuasmProgram program;
};

class DapSession {
public:
    struct Host {
        std::function<void(const std::string& body)> send;   // one message, framed by the part
        std::function<void()> dropClient;                    // after `disconnect`
        std::function<void()> quitProgram;                   // `<prefix>/quit`
    };
    DapSession(const DapDeps&, calcu::sessions::SessionContext&, Host);
    ~DapSession();
    DapSession(const DapSession&) = delete;
    DapSession& operator=(const DapSession&) = delete;

    // A message of the client (requests only; anything else is passed over).
    void handle(const Value& message);
    // After every host call and every message: output lines, a new machine
    // told once no operation runs, and a pause told as `stopped`.
    void poll();
    void machineChanged();
    // An operation ended or was stopped: ours answers its request.
    void operationEnded();
    // The session's breakpoints and watches go, a paused machine
    // resumes. Once.
    void end();
    // Disconnect in the Settings: the client is told first.
    void toldToGo();
    void output(const std::string& text, const std::string& category = "console");
    // Its client is gone and another came: nothing more is sent.
    void detach() { host_ = Host{}; }

    bool active() const { return active_; }
    bool operationRuns() const { return opRunning_; }
    // `disconnect` or `<prefix>/quit` was answered: the part drops the client.
    bool closing() const { return closing_; }
    // The machine should run now: a session that has it running (the harness).
    bool wantsTime() const;

private:
    using Body = Value::Object;
    // ── Transport ──
    void respond(const Value& request, bool success, Body body, const std::string& message);
    void event(const std::string& name, Body body = {});
    void sendBreakpointChanges(const std::vector<BreakpointStatus>& changed);

    // ── Requests answered at once ──
    void initialize(Body* body, std::string* error);
    void configurationDone(std::string* error);
    void threads(Body* body, std::string* error);
    void stackTrace(const Value& args, Body* body, std::string* error);
    void scopes(const Value& args, Body* body, std::string* error);
    void variables(const Value& args, Body* body, std::string* error);
    void setVariable(const Value& args, Body* body, std::string* error);
    void setBreakpoints(const Value& args, Body* body, std::string* error);
    void setFunctionBreakpoints(const Value& args, Body* body, std::string* error);
    void setInstructionBreakpoints(const Value& args, Body* body, std::string* error);
    void dataBreakpointInfo(const Value& args, Body* body, std::string* error);
    void setDataBreakpoints(const Value& args, Body* body, std::string* error);
    void continueRequest(Body* body, std::string* error);
    void pause(std::string* error);
    void step(const Value& args, StepKind kind, std::string* error);
    void disassemble(const Value& args, Body* body, std::string* error);
    void readMemory(const Value& args, Body* body, std::string* error);
    void writeMemory(const Value& args, Body* body, std::string* error);
    void evaluate(const Value& args, Body* body, std::string* error);
    void displayText(Body* body, std::string* error);
    void source(const Value& args, Body* body, std::string* error);
    void apply(const Value& args, Body* body, std::string* error);
    // ── The Debug Console's commands (DapConsole.cpp) ──
    // Whether `evaluate`'s arguments are a console command (context `repl`):
    // `asm …`, or a line of the block that runs.
    bool consoleCommand(const Value& args) const;
    void console(const Value& args, Body* body, std::string* error);
    // The mini-assembler's records go (a launch, a reset, a load, a new
    // machine); its labels stay until the next launch.
    void forgetAsm();

    // ── Requests answered at the end of an operation (DapSetup.cpp) ───────
    // attach/launch, restart, <prefix>/load, <prefix>/reset: false when it
    // is refused before anything starts (`error`).
    bool startOperation(const Value& request, std::string* error);
    calcu::sessions::Task<calcu::sessions::OperationResult> runRequest(calcu::sessions::OperationContext&, Value request);
    // The set-up with `config`; false with `error`.
    calcu::sessions::Task<bool> setUp(calcu::sessions::OperationContext&, Value config, std::string* error);
    // Build & Load of `program`; the reply's body into `body` (may be null).
    // In the set-up the starting command goes into `startCommand` for the
    // set-up to type; without it (null) it is typed at once.
    calcu::sessions::Task<bool> buildAndLoad(calcu::sessions::OperationContext&, Value program, std::string* startCommand,
                                             Body* body, std::string* error);
    // Build & Load's clean start: from the configuration's preset, else the
    // model's (the configuration's `model`, else the running one) startup
    // preset, else a Cold boot to key readiness (the built-in default
    // machine, rebuilt, where the source names modules). The source's
    // `modules` go in on top, each replacing what the preset puts there.
    calcu::sessions::Task<bool> cleanStart(calcu::sessions::OperationContext&, std::string* how, std::string* error,
                                           calcu::presets::SourceModules modules = {});
    // Reset or Cold boot without the run to key readiness, standing at
    // the reset vector.
    bool resetBare(bool coldBoot, std::string* error);
    // The configuration's `model` where no preset sets the machine up: its
    // built-in default machine, where another model runs (*built). False
    // with the reason when it cannot run.
    // The variant `model` is built in by its setting [rom].
    calcu::startup::StartRom startRomOf(const calcu::machine::ModelId& model) const;
    bool buildModel(bool* built, std::string* error);
    // Pause cpu, landed between two instructions.
    calcu::sessions::Task<void> pauseNow(calcu::sessions::OperationContext&);
    void bindStatic(const Value& item, bool isListing);
    bool programInMemory(const Value& program, calcu::debugger::LoadRequest* req, InMemoryProgram* out,
                         std::string* error) const;

    // ── ROM sources and documents disassembled on the fly (DapSources.cpp) ──
    // The listings and ROM sources go; the documents made on the fly too,
    // unless kept for the machine that follows (each line is checked
    // against memory, so one of another machine shows nowhere).
    void clearSources(bool keepDocuments);
    // The ROM sources of the configuration's `romSources` that
    // fit the ROM images of the machine as built, then the documents made
    // on the fly again, after them. Once per machine (rebindListings()).
    void bindRomSources();
    void bindRomSourceFiles();
    // The source line of `pc` on `thread` now: a listing's or ROM source's,
    // else a line of a document disassembled on the fly around it.
    bool frameSource(int thread, std::uint16_t pc, calcu::debugger::SourceLocation* out);
    bool disassembleAround(int thread, std::uint16_t pc, calcu::debugger::SourceLocation* out);
    // The source map's name of a DAP `source`: a document's key, else the
    // absolute path.
    std::string sourceKey(const Value& source) const;

    // ── Helpers ──
    calcu::debugger::RunControl& runControl() const;
    DapTargets targets() const;
    bool ready(std::string* error) const;
    void applyBreakpoints();
    std::vector<BreakpointStatus> rebindListings();
    void typeCommand(const std::string& line);
    void resume();
    void pauseMachine(bool entry);
    void noteRunning() {
        lastPaused_ = false;
        entryPending_ = false;
    }
    int threadOf(const Value& args) const;
    int threadForCpu(const std::string& cpu) const;
    Value sourceObject(const std::string& path) const;
    Value statusObject(const BreakpointStatus& st) const;
    Value::Array registerVariables(int frameId) const;
    Value::Array flagVariables(int frameId) const;
    Value::Array bankVariables(int frameId) const;
    std::vector<Register> frameRegisters(int frameId) const;
    calcu::debugger::ExpressionContext frameContext(int frameId) const;
    std::string instructionText(int thread, std::uint16_t pc) const;
    // The source map's label of an address on `thread`, by the banks in now.
    std::function<std::string(std::uint16_t)> namer(int thread) const;
    bool memoryArgs(const Value& args, int* thread, std::uint16_t* addr, bool* second, std::string* error) const;
    // Whether `command` is the product's request `<prefix>/<name>`, under
    // its prefix or an alias of it.
    bool isProductRequest(const std::string& command, std::string_view name) const;
    // The prefix the client goes by: its `adapterID` where that is an alias.
    const std::string& prefixOf(const Value& initializeArgs) const;
    // The model `config` is for: its preset's, its `model`, else the running
    // machine's.
    calcu::machine::ModelId modelFor(const Value& config) const;
    calcu::machine::ModelId runningModel() const;   // empty without a machine
    // What the configuration's preset is loaded for: its "model", else the running machine.
    calcu::startup::PresetTarget presetTarget(const Value& config) const;

    DapDeps deps_;
    calcu::sessions::SessionContext& ctx_;
    Host host_;
    std::int64_t seq_ = 1;
    bool active_ = false;
    bool closing_ = false;
    bool ended_ = false;

    calcu::debugger::SourceMap map_;
    // A document disassembled on the fly: the `source` request's content,
    // in the source map under `key` (`binding`), so that breakpoints set in
    // it hold over a reload; the session's end drops it.
    struct Generated {
        int ref = 0;
        int thread = 1;
        std::string name, key, text;
        calcu::debugger::Listing listing;
        calcu::debugger::Qualifier qualifier;
        int binding = 0;
    };
    std::vector<Generated> generated_;
    std::vector<int> romBindings_;
    std::optional<std::uint64_t> romGeneration_;   // the machine the ROM sources are bound for
    DapBreakpoints breakpoints_;
    DapBreakpoints::SymbolLookup symbols_;
    bool stopOnEntry_ = false;
    // The program loaded last with `debugInfo` (Build & Load, `<p>/apply`):
    // what an apply replaces. None after a load from files.
    std::optional<InMemoryProgram> inMemory_;
    // The console's mini-assembler, and per record of it the listing lines
    // its write made stale and the binding of its labels.
    calcu::debugger::MiniAssembler asm_{nullptr};
    struct AsmMarks {
        std::vector<calcu::debugger::SourceMap::LineRef> lines;
        int labels = 0;
    };
    std::map<int, AsmMarks> asmMarks_;
    Value launchArgs_;     // the client's attach arguments, for restart
    Value attachConfig_;   // effectiveConfig() of them

    // Events.
    bool lastPaused_ = false;
    bool entryPending_ = false;
    bool replacedPending_ = false;
    std::uint64_t seenGeneration_ = 0;   // the machine the session knows (the set-up's own builds are known)

    // The operation of a request.
    bool opRunning_ = false;
    std::optional<Value> pendingRequest_;
    bool tellStopAtEnd_ = false;   // the end leaves a pause to be told (entry)
    bool resumeAtEnd_ = false;     // the end resumes the machine
};

// Memory references are plain numbers: VS Code's disassembly view parses
// them (and every instruction address) as one.
std::string memoryReference(int thread, std::uint16_t addr, bool second = false);
bool parseMemoryReference(const std::string& ref, int* thread, std::uint16_t* addr, bool* second);

} // namespace calcu::dap
