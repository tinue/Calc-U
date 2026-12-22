#pragma once
#include "startup/MachineControl.hpp"
#include "startup/PresetLoader.hpp"
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// The stand-in for the presets' loader, for the tests that use a startup
// preset. A preset is a name with a scripted plan: it builds the plan
// through MachineControl (BuildOrigin::StartupPreset) and runs `steps` ticks,
// or cannot be read, or fails after building. A name it does not know is a
// file that is gone.

namespace calcu::startup::test {

class TestPresetLoader final : public PresetLoader {
public:
    enum class Script { Build, Unreadable, FailAfterBuild };
    struct Preset {
        MachinePlan plan;
        Script script = Script::Build;
        machine::Ticks steps = 1'000;   // what its steps run
    };

    sessions::Task<PresetLoad> load(std::string ref, PresetTarget target, MachineControl& control,
                                    sessions::OperationContext& c) override {
        calls.emplace_back(ref, target);
        const auto it = presets.find(ref);
        if (it == presets.end()) co_return PresetLoad{PresetLoad::Outcome::CannotLoad, "the file " + ref + " is gone"};
        Preset p = it->second;
        if (!p.plan.variant && target.startup) p.plan.variant = target.variant;
        if (p.script == Script::Unreadable)
            co_return PresetLoad{PresetLoad::Outcome::CannotLoad, "the file " + ref + " cannot be read"};
        if (target.startup && p.plan.model != target.model)
            co_return PresetLoad{PresetLoad::Outcome::CannotLoad, "it is for the " + p.plan.model.value};
        if (auto refused = control.build(c.session(), p.plan, BuildOrigin::StartupPreset))
            co_return PresetLoad{PresetLoad::Outcome::CannotLoad, refused->reason};
        co_await c.run(p.steps);
        if (p.script == Script::FailAfterBuild)
            co_return PresetLoad{PresetLoad::Outcome::FailedWhileRunning, "the tape broke"};
        co_return PresetLoad{};
    }

    std::map<std::string, Preset> presets;
    std::vector<std::pair<std::string, PresetTarget>> calls;
};

} // namespace calcu::startup::test
