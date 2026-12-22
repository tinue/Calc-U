#include "startup/StartRom.hpp"
#include "machine/Names.hpp"
#include "settings/Startup.hpp"

namespace calcu::startup {

StartRom startRom(const MachineControl& control, const settings::SettingsFile& settings, const machine::ModelId& model) {
    StartRom out{model, std::nullopt, {}};
    const std::string set = settings::startupRom(settings, model.value);
    const machine::MachineDescriptor* d = control.product().catalogue().model(model);
    if (set.empty() || !d) return out;
    const std::optional<machine::VariantId> v = machine::variantNamed(d->variants, set);
    if (!v) return out;   // the declaration offers only the model's variants
    if (const auto why = control.cannotRun(model, v))
        out.problem = *why + " It starts in its default variant" +
                      (d->defaultVariant ? ", " + d->defaultVariant->value : std::string()) + ".";
    else
        out.variant = v;
    return out;
}

MachinePlan builtInPlan(MachineControl& control, const StartRom& rom) {
    MachinePlan plan = control.product().builtInDefault(rom.model);
    if (rom.variant) plan.variant = rom.variant;
    return plan;
}

void tellStartRom(sessions::SessionContext& c, const MachineControl& control, const StartRom& rom) {
    const auto& built = control.lastBuild();
    if (rom.problem.empty() || !built || built->plan.model != rom.model || built->plan.variant) return;
    c.notice(rom.problem);
    c.appLog().warn("[rom] " + rom.model.value + ": " + rom.problem);
}

} // namespace calcu::startup
