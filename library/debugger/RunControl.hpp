#pragma once
#include "debugger/Breakpoints.hpp"
#include "debugger/ExecutionCounter.hpp"
#include "debugger/Levels.hpp"
#include "debugger/Profile.hpp"
#include "debugger/RunState.hpp"
#include "debugger/TraceSession.hpp"
#include "debugger/WatchLog.hpp"
#include "machine/DebugTarget.hpp"
#include "sessions/MachineSession.hpp"
#include "sessions/SessionPart.hpp"
#include "sessions/Topics.hpp"
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// The run control: one per app session, owned by the DebuggerPart, whether
// or not anything uses it; the machine session's AdvanceGate. Its state is
// Running, PausePending, Paused or Stepping; MachineSession::paused() is
// true exactly while it is Paused. It runs on the session's thread and holds
// no lock.
//
// The calls (pause, resume, step, pause-on-start) are the same whoever makes
// them: the session commands (DebuggerPart), the preset steps
// (DebuggerSteps), the harness (through the commands) and the buttons. A call that waits for the pause
// to land gives its CallId; the reply goes out then, with the run state.

namespace calcu::debugger {

enum class StepKind { In, Over, Out };

// A step's test, asked after each counted step (in or over) of its target;
// true: go on, up to the count. The DAP's source-line steps (Calc-U-1600
// app/dap/) are one such step: on until the source line changes, in the
// gate's pieces, ending at a breakpoint.
using StepTest = std::function<bool(const machine::DebugTarget&)>;

class RunControl final : public sessions::AdvanceGate,
                         public machine::InstructionObserver,
                         public machine::AccessObserver {
public:
    RunControl(LevelRules&, TraceSession&, WatchLog&);
    void bind(sessions::SessionContext& c, sessions::StateTopic* runState) {
        ctx_ = &c;
        topic_ = runState;
        publish();
    }

    // The gate of the machine session.
    machine::Ticks advance(machine::Machine&, machine::Ticks atLeast, bool& stoppedEarly) override;
    bool stopAfter(const machine::InstructionEvent&) override;
    void accessed(std::size_t target, std::size_t space, std::uint64_t address, std::optional<std::uint32_t> bank,
                  bool write) override {
        counter_.accessed(target, space, bank, address, write);
    }

    struct Result {
        bool ok = true;
        std::string reason;     // when refused
        bool deferred = false;  // the reply comes when the pause lands
    };
    Result pause(const LevelName&, sessions::CallId call = 0);
    Result resume();
    Result step(const LevelName&, std::uint64_t count, std::optional<machine::DebugTargetId> target, StepKind,
                sessions::CallId call = 0, StepTest until = {});
    Result pauseOnStart(std::optional<LevelName>);                // nullopt: off
    void pauseAtStart();
    // An event outside an advance on which an armed start fires (Calc-U-59's
    // ASM overlay entered at 1800): paused with the reason
    // pause-on-start when `level` is armed and the machine runs; else false.
    bool fireStart(const LevelName& level);
    void restarted(RestartKind);                                  // Reset, Cold boot, a new machine
    void sync();                                                  // when the machine changed

    RunState state() const;
    bool paused() const { return mode_ == Mode::Paused; }
    bool running() const { return mode_ == Mode::Running; }
    BreakpointTable& table() { return table_; }
    Profile& profile() { return profile_; }
    // What the profile, the coverage and a product's views count; while it
    // counts, the machine feeds it (ExecutionSink) or, where the machine
    // feeds none, the observer sees every instruction.
    ExecutionCounter& counter() { return counter_; }
    const ExecutionCounter& counter() const { return counter_; }
    LevelRules& rules() { return rules_; }
    // The refusal when the machine offers no target to control, else none.
    std::optional<std::string> refusal() const;

private:
    enum class Mode { Running, PausePending, Paused, Stepping };
    enum class Landed { None, StartFired, PauseLanded, StepDone };

    machine::Checks checks();
    void feed();   // the counter to the machine as its sink while it counts
    void onStop(const machine::DebugStop&, machine::Debugging&);
    void land();
    void enterPaused(LevelName, RunState::Reason, std::vector<RunState::Hit> hits = {});
    void finishCalls();
    void publish();
    bool stepDoneAfter(const machine::InstructionEvent&);
    bool countedStepDone(const machine::DebugTarget&);
    machine::Debugging* debugging() const;

    LevelRules& rules_;
    TraceSession& trace_;
    WatchLog& watchLog_;
    sessions::SessionContext* ctx_ = nullptr;
    sessions::StateTopic* topic_ = nullptr;
    BreakpointTable table_;
    ExecutionCounter counter_;
    Profile profile_{counter_};
    bool machineCounts_ = false;   // the machine feeds the counter itself
    std::uint64_t seenGeneration_ = 0;

    Mode mode_ = Mode::Running;
    LevelName level_ = kCpu;   // pending, paused or stepping
    RunState::Reason reason_ = RunState::Reason::Pause;
    std::vector<RunState::Hit> hits_;
    std::optional<LevelName> armed_;
    bool pauseAtStart_ = false;
    std::vector<sessions::CallId> calls_;   // replies that wait for the pause
    Landed landed_ = Landed::None;
    LevelName firedLevel_ = kCpu;

    // Stepping.
    StepKind kind_ = StepKind::In;
    StepTest until_;
    std::size_t stepTarget_ = 0;
    std::uint64_t left_ = 0;
    int repeats_ = 0;
    bool overCall_ = false;
    std::uint64_t depth0_ = 0;
};

} // namespace calcu::debugger
