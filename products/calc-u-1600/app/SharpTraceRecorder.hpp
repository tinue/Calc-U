#pragma once
#include <memory>
#include <string>

#include "debugger/TraceSession.hpp"
#include "machine/Machine.hpp"

// Calc-U-1600's trace recorder: the records
// of the core's trace (the c1600.trace-records kind) into the library's
// trace file, in the PC-1500/1600's trace format, version 4: header `PC15`, the
// session start and end, the instructions of the LH5801 or LH5803 and of the
// Z-80, gap records; both CPUs of a PC-1600 in one file. The button's file is
// named after the model (app/Families): CALCU1500_TRACE.bin, CALCU1500A_TRACE.bin,
// CALCU1600_TRACE.bin. tools/read_trace.py reads the files unchanged.

namespace cu1600 {

// `buttonFile`: the button's file; nullptr for a machine without the kind.
std::unique_ptr<calcu::debugger::TraceRecorder> makeSharpTraceRecorder(calcu::machine::Machine&, std::string buttonFile);

} // namespace cu1600
