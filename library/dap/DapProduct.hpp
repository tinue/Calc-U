#pragma once
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "debugger/AttachKeys.hpp"
#include "debugger/BuildAndLoad.hpp"
#include "debugger/Listing.hpp"
#include "machine/Ids.hpp"
#include "sessions/Value.hpp"

namespace calcu::machine {
class Machine;
struct DisplayOutput;
} // namespace calcu::machine

// What a product gives its DAP server: everything the debugger does not
// know of the machines (their CPUs' names in a configuration, their
// listings and loaders, how their display reads), and the names it is
// known by. A product without one has no DAP server.

namespace calcu::dap {

struct DapProduct {
    // The requests of its own (help, the VS Code extension): <prefix>/load,
    // <prefix>/reset, <prefix>/display-text, <prefix>/quit.
    std::string prefix;                                  // "c1600"
    std::string name;                                    // "Calc-U-1600", in what a client is told
    int defaultPort = 0;                                 // [debug] dap-port where it has none
    const calcu::debugger::attach::Tables* keys = nullptr;
    // A configuration's `cpu` values and the targets they name; any other
    // (or none) is the first target.
    std::vector<std::pair<std::string, calcu::machine::DebugTargetId>> cpus;
    const calcu::debugger::ListingFormats* listings = nullptr;
    calcu::debugger::ProgramLoad loadProgram;
    // A `program` block refused before anything is done (a key the
    // product's loader does not take); none: it is checked by the keys alone.
    std::function<std::optional<std::string>(const calcu::sessions::Value& program)> refuseProgram;
    // The display as <prefix>/display-text answers it.
    std::function<calcu::sessions::Value(calcu::machine::Machine&, const calcu::machine::DisplayOutput&)> displayText;
};

} // namespace calcu::dap
