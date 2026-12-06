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
    const SourceMap* m = &map;
    calcu::debugger::StepTest sameLine = [m, thread, from](const calcu::machine::DebugTarget& t) {
        SourceLocation now;
        const calcu::debugger::BankMatch match = [&t](int, const calcu::debugger::Qualifier& k, std::uint16_t a) {
            return k.holds(t, a);
        };
        const calcu::debugger::CodePeek peek = [&t](int, std::uint16_t a, std::uint8_t* v) {
            const calcu::machine::CellRead c = t.peek(t.info().codeSpace, a, {});
            if (c.kind != calcu::machine::CellRead::Value) return false;
            *v = static_cast<std::uint8_t>(c.value);
            return true;
        };
        if (!m->lookup(thread, static_cast<std::uint16_t>(t.nextAddress()), match, &now, peek)) return false;
        return now.file == from.file && now.line == from.line;
    };
    return control.step(calcu::debugger::kCpu, kLineStepLimit, target, lib, 0, std::move(sameLine), through);
}

} // namespace calcu::dap
