#pragma once
#include "debugger/TraceSession.hpp"
#include "machine/DebugTarget.hpp"
#include "sessions/SessionPart.hpp"
#include <cstddef>
#include <memory>
#include <optional>
#include <string>

// The watch log: one at a time, a text file (docs/formats/watch-log.md) with
// a line for each hit of a watch of mode Log. It lives where traces live
// (the trace folder, or memory handed over with KeepFile on the Web) and
// keeps the trace's size limit; a new machine ends it as it ends a trace.

namespace calcu::debugger {

inline constexpr const char* kWatchLogFormat = "calcu-watch-log 1";   // the header line

class WatchLog {
public:
    enum class Ending { Off, NewMachine, Limit };

    // The trace's folder, hand-over and size limit.
    explicit WatchLog(const TraceSession& t) : trace_(t) {}
    // A name with `/` or `\` is refused; a running log ends first. The
    // reason when it does not start.
    std::optional<std::string> start(sessions::SessionContext&, std::string name);
    void end(sessions::SessionContext&, Ending);
    // One line for a hit of target `target` (an index of `d`); nothing while no log runs.
    void hit(sessions::SessionContext&, const machine::Debugging& d, std::size_t target, const machine::WatchHit&);
    bool running() const { return file_ != nullptr; }
    const std::string& name() const { return name_; }

private:
    void put(sessions::SessionContext&, const std::string& line);

    const TraceSession& trace_;
    std::unique_ptr<TraceFile> file_;
    std::string name_;
};

// One line of the log, without its line end.
std::string watchLogLine(const machine::Debugging&, std::size_t target, const machine::WatchHit&,
                         std::optional<std::uint64_t> cycle);

} // namespace calcu::debugger
