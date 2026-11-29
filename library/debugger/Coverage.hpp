#pragma once
#include "debugger/ExecutionCounter.hpp"
#include "debugger/TraceSession.hpp"
#include "machine/DebugTarget.hpp"
#include "sessions/SessionPart.hpp"
#include <optional>
#include <string>

// The coverage file (docs/formats/coverage.md): every cell the execution
// counter counted, with its exec count and its read and write marks. It is
// saved where traces live (the trace folder, or memory handed over with
// KeepFile on the Web) and keeps the trace's size limit.

namespace calcu::debugger {

inline constexpr const char* kCoverageFormat = "calcu-coverage 1";   // the header line starts with it

// The file's text; an empty product or model is `-`.
std::string coverageText(const ExecutionCounter&, const machine::Debugging&, const std::string& product,
                         const std::string& model);

// Saves `text` as `name` (no folder). The reason when it is not saved.
std::optional<std::string> saveCoverage(sessions::SessionContext&, const TraceSession&, const std::string& name,
                                        const std::string& text);

} // namespace calcu::debugger
