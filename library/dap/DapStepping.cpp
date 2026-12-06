#include "dap/DapStepping.hpp"

namespace calcu::dap {

using calcu::debugger::SourceLocation;
using calcu::debugger::SourceMap;

bool locate(const DapTargets& targets, const SourceMap& map, int thread, SourceLocation* out) {
    if (!targets.valid()) return false;
    return map.lookup(thread, targets.pc(thread), targets.bankMatch(), out, targets.codePeek());
}

calcu::debugger::RunControl::Result step(calcu::debugger::RunControl& control, const DapTargets& targets,
                                         const SourceMap& map, int thread, StepKind kind, bool line, bool verbose) {
    using LibKind = calcu::debugger::StepKind;
    if (!targets.valid()) return {false, "The machine offers no debug target."};
    const calcu::machine::DebugTargetId target = targets.targetId(thread);
    const bool through = !verbose && kind != StepKind::Instruction && line;
    if (kind == StepKind::Out) return control.step(calcu::debugger::kCpu, 1, target, LibKind::Out, 0, {}, through);
    const LibKind lib = kind == StepKind::Over ? LibKind::Over : LibKind::In;
    SourceLocation from;
    if (kind == StepKind::Instruction || !line || !locate(targets, map, thread, &from))
        return control.step(calcu::debugger::kCpu, 1, target, lib, 0, {}, through);
    // With a source line: on while the thread is on the same source line; a step that
    // leaves the source shows the disassembly there.
    calcu::debugger::StepTest sameLine = [m = &map, thread, from, match = targets.bankMatch(),
                                          peek = targets.codePeek()](const calcu::machine::DebugTarget& t) {
        SourceLocation now;
        if (!m->lookup(thread, static_cast<std::uint16_t>(t.nextAddress()), match, &now, peek)) return false;
        return now.file == from.file && now.line == from.line;
    };
    return control.step(calcu::debugger::kCpu, kLineStepLimit, target, lib, 0, std::move(sameLine), through);
}

} // namespace calcu::dap
