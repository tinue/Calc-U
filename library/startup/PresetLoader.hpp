#pragma once
#include "machine/Ids.hpp"
#include "sessions/Operation.hpp"
#include <optional>
#include <string>

// The seam the presets part (PresetsPart) fills: it loads a startup preset.
// The tests use a stand-in (startup/tests/TestPresetLoader.hpp).

namespace calcu::startup {

class MachineControl;

struct PresetLoad {
    enum class Outcome { Built, CannotLoad, FailedWhileRunning };
    Outcome outcome = Outcome::Built;
    std::string reason;   // an English sentence (CannotLoad, FailedWhileRunning)
};

// What a preset is loaded for: the model that runs or is being started. A
// preset with `family:` alone builds that model in `variant` (nullopt: its
// default one).
struct PresetTarget {
    machine::ModelId model;
    std::optional<machine::VariantId> variant;
    // The model's startup preset: a `model:` has to name `model`, and
    // `variant` is built where it names none. Else a preset the user or the
    // start names: `model:` decides alone.
    bool startup = false;
};

class PresetLoader {
public:
    // Reads the preset `ref` (a bundled path or the [preset] value). On a read
    // error or a preset that is not for the target's model,
    // or a build that is refused: CannotLoad, nothing built
    // Otherwise it builds the preset's machine through
    // control.build(plan, StartupPreset), from a cold boot (a preset always cold boots), and
    // runs its steps; a failure from then on is FailedWhileRunning and leaves
    // the machine as far as it got.
    virtual sessions::Task<PresetLoad> load(std::string ref, PresetTarget target, MachineControl& control,
                                            sessions::OperationContext&) = 0;
    // The models the preset `ref` is for: its `model:`, else those of its
    // `family:`; empty where its header cannot be read.
    virtual std::vector<machine::ModelId> modelsOf(const std::string& ref) const = 0;

protected:
    ~PresetLoader() = default;
};

} // namespace calcu::startup
