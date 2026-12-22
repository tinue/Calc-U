#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "debugger/AttachKeys.hpp"
#include "debugger/BuildAndLoad.hpp"
#include "debugger/Qualifier.hpp"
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

// The version of the protocol (docs/DAP.md, Protocol version, says when it
// is raised), in <prefix>/hello.
inline constexpr const char* kDapVersion = "1.1";

// Where a part of a ROM image of the machine runs, for the ROM
// sources (debugger/RomSource): a source binds where the MD5 its header
// names is that of the image's part.
struct RomPlacement {
    std::string file;                     // the ROM set's file
    std::size_t offset = 0, length = 0;   // the part of it; length 0: to its end
    // The CPUs that run it: the first of them the machine has.
    std::vector<calcu::machine::DebugTargetId> cpus;
    std::uint16_t address = 0;            // where the part's first byte is seen
    calcu::debugger::Qualifier key;       // the bank state it is seen in
};

struct DapProduct {
    // The requests of its own (help, the VS Code extension): <prefix>/load,
    // <prefix>/reset, <prefix>/display-text, <prefix>/quit; its event
    // <prefix>/hello.
    std::string prefix;                                  // "c1600"
    // Prefixes a client may use instead: its `adapterID` in `initialize`
    // names the one <prefix>/hello comes with; requests take any.
    std::vector<std::string> prefixAliases;
    std::string name;                                    // "Calc-U-1600", in what a client is told
    std::string version;                                 // the product's release, in <prefix>/hello
    int defaultPort = 0;                                 // [debug] dap-port where it has none
    calcu::debugger::attach::TablesOf keys;              // by model; an empty or unknown one gets some table too
    // A configuration's `cpu` values and the targets they name; any other
    // (or none) is the first target.
    std::vector<std::pair<std::string, calcu::machine::DebugTargetId>> cpus;
    calcu::debugger::ProgramLoad loadProgram;
    // A `program` block refused before anything is done (a key the
    // product's loader does not take); none: it is checked by the keys alone.
    std::function<std::optional<std::string>(const calcu::machine::ModelId&, const calcu::sessions::Value& program)> refuseProgram;
    // Every ROM image part a published source may cover, whatever the model:
    // those of the files the machine as built uses count.
    std::vector<RomPlacement> romPlacements;
    // The display as <prefix>/display-text answers it.
    std::function<calcu::sessions::Value(calcu::machine::Machine&, const calcu::machine::DisplayOutput&)> displayText;
};

} // namespace calcu::dap
