#include "app/SharpDebuggerSetup.hpp"

#include "app/Families.hpp"
#include "debugger/ListingSymbolReaders.hpp"

namespace cu1600 {

const std::vector<std::pair<std::string, calcu::machine::DebugTargetId>>& cpuNames() {
    using calcu::machine::DebugTargetId;
    static const std::vector<std::pair<std::string, DebugTargetId>> names{{"lh5801", DebugTargetId{"LH5801"}},
                                                                          {"z80", DebugTargetId{"SC7852"}},
                                                                          {"lh5803", DebugTargetId{"LH5803"}},
                                                                          {"sc61860", DebugTargetId{"SC61860"}}};
    return names;
}

calcu::debugger::DebuggerSetup sharpDebuggerSetup() {
    calcu::debugger::DebuggerSetup d;
    d.rules = nullptr;   // CpuOnlyRules
    d.trace.recorder = [](calcu::machine::Machine& m) { return makeTraceRecorder(m); };
    d.trace.handOver = false;   // the Web fails a trace
    d.symbolReaders = calcu::debugger::listingSymbolReaders();
    d.runControlSteps = [](const calcu::machine::ModelId&) { return false; };   // none on the Sharp models
    // The console's mini-assembler: cuasm's CPU of each target, the Z-80's
    // undocumented instructions as `cpu=z80u`, the listing's qualifier keys.
    d.miniAsm.cpus = cpuNames();
    d.miniAsm.variants = {{"z80u", "z80"}};
    d.miniAsm.keys = familyAttachKeys();
    return d;
}

} // namespace cu1600
