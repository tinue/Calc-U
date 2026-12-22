#include "app/SharpDebuggerSetup.hpp"

#include "Debug/AttachKeys.hpp"
#include "app/SharpTraceRecorder.hpp"
#include "debugger/ListingSymbolReaders.hpp"

namespace cu1600 {

calcu::debugger::DebuggerSetup sharpDebuggerSetup() {
    calcu::debugger::DebuggerSetup d;
    d.rules = nullptr;   // CpuOnlyRules
    d.trace.recorder = [](calcu::machine::Machine& m) { return makeSharpTraceRecorder(m); };
    d.trace.handOver = false;   // the Web fails a trace
    d.symbolReaders = calcu::debugger::listingSymbolReaders();
    d.runControlSteps = [](const calcu::machine::ModelId&) { return false; };   // none on the Sharp models
    // The console's mini-assembler: cuasm's CPU of each target, the Z-80's
    // undocumented instructions as `cpu=z80u`, the listing's qualifier keys.
    using calcu::machine::DebugTargetId;
    d.miniAsm.cpus = {{"lh5801", DebugTargetId{"LH5801"}}, {"z80", DebugTargetId{"SC7852"}}, {"lh5803", DebugTargetId{"LH5803"}}};
    d.miniAsm.variants = {{"z80u", "z80"}};
    d.miniAsm.keys = calcu::debugger::attach::forEveryModel(debug::attach::kTables);
    return d;
}

} // namespace cu1600
