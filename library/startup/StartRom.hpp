#pragma once
#include "machine/Ids.hpp"
#include "sessions/SessionPart.hpp"
#include "settings/SettingsFile.hpp"
#include "startup/MachineControl.hpp"
#include <optional>
#include <string>

// The variant a model starts in by its setting [rom] <model>: at the start, a
// model switch and the debugger's clean start, also with a startup preset
// that names no variant. A preset the user loads does not follow it: it runs
// the same everywhere.

namespace calcu::startup {

struct StartRom {
    machine::ModelId model;
    std::optional<machine::VariantId> variant;   // nullopt: the default variant
    std::string problem;   // the variant set cannot run, so the default one is taken: the sentence that says so
};

StartRom startRom(const MachineControl&, const settings::SettingsFile&, const machine::ModelId&);

// The product's built-in default machine of rom.model in that variant.
MachinePlan builtInPlan(MachineControl&, const StartRom& rom);

// After a build that succeeded: the notice and the app log line of a problem,
// where the machine took the default variant for it (a startup preset that
// names its own did not).
void tellStartRom(sessions::SessionContext&, const MachineControl&, const StartRom&);

} // namespace calcu::startup
