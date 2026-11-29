#pragma once
#include "roms/Lookup.hpp"
#include "roms/RomSet.hpp"
#include "sessions/Payload.hpp"
#include "sessions/Messages.hpp"
#include "sessions/Operation.hpp"
#include "sessions/SessionPart.hpp"
#include "settings/SettingsFile.hpp"
#include "startup/MachineControl.hpp"
#include "startup/PresetLoader.hpp"
#include "startup/ProductMachines.hpp"
#include <memory>
#include <optional>
#include <string>

// The startup session part: the commands that
// change the machine and the start of a product, each an operation of the
// app session. PeripheralsPart comes before it in AppSessionSetup::parts, so
// that the real-time clocks get the host's time at a build and at the end of
// every operation.
//
// A model or variant that cannot run (MachineControl::runnable: the ROM set,
// the host) is never built: `start` takes the startup model among those
// that can run (settings::startupModel), `model` and `variant` refuse it
// naming the files it lacks, or that the app has no faceplate for it.
//
// Commands (library names, no prefix): `start {model?, preset?}`,
// `model {name}`, `variant {name}`, `attach {place, peripheral, variant?}`,
// `detach {place}`, `reset`, `cold-boot`, `power-cycle`. `model`, `reset`
// and `cold-boot` end a running operation (only when the handler starts
// one); the others are refused while one runs, even where they would be
// Done.

namespace calcu::startup {

inline const sessions::CommandName kModelCommand{"model"};
inline const sessions::CommandName kVariantCommand{"variant"};
inline const sessions::CommandName kAttachCommand{"attach"};
inline const sessions::CommandName kDetachCommand{"detach"};
inline const sessions::CommandName kResetCommand{"reset"};
inline const sessions::CommandName kColdBootCommand{"cold-boot"};
inline const sessions::CommandName kPowerCycleCommand{"power-cycle"};
// `start` is sessions::kStartCommand.

inline constexpr const char* kStartedAlready = "The product has started already.";   // `start` is accepted once per app session

struct StartupSetup {
    MachineControl& control;              // the product's machines, the ROM set and what can run with it
    settings::SettingsFile& settings;     // [startup] model, last-model; [preset]
    PresetLoader* loader = nullptr;       // the PresetsPart; none: [preset] is not read
    // The ROM lookup found files missing or bad: the topic `roms-missing`
    // holds its text for the frontends. When no model can run the start is
    // refused with it; else the start takes a model that can run, with a
    // notice and an app log warning that name what cannot.
    std::optional<roms::RomsMissing> romsMissing;
    // The product the text of `roms-missing` names ("Calc-U-1403 cannot
    // start: …"); it names only the models the host draws.
    std::string productName;
};

// The topic `roms-missing` {text}, set only when files are missing or bad
// (the frontends show it while nothing has started).
inline const sessions::TopicName kRomsMissingTopic{"roms-missing"};
struct RomsMissingState final : sessions::PayloadOf<RomsMissingState> {
    static constexpr sessions::PayloadKind kKind{"roms-missing"};
    roms::RomsMissing missing;
    std::string text;   // roms::describe(missing) for the product and the models the host draws
    bool same(const RomsMissingState& o) const { return text == o.text; }
    sessions::Value toValue() const override { return sessions::Value::object({{"text", text}}); }
};

class StartupPart final : public sessions::SessionPart {
public:
    explicit StartupPart(StartupSetup);
    MachineControl& control() { return setup_.control; }

    void attach(sessions::SessionSetup&) override;
    // [startup] last-model, but not for the machine of a start that took
    // another model because the one the settings name cannot run.
    void machineChanged(sessions::SessionContext&) override;
    void operationEnded(sessions::SessionContext&) override;   // regular speed after a build

private:
    enum class Restart { Reset, ColdBoot, PowerCycle };
    // The start for `model`: its startup preset, else its built-in default.
    sessions::Task<sessions::OperationResult> buildFor(sessions::OperationContext&, machine::ModelId model,
                                                       std::string preset, BuildOrigin origin);
    sessions::Task<sessions::OperationResult> switchVariant(sessions::OperationContext&, machine::VariantId);
    sessions::Task<sessions::OperationResult> changePlug(sessions::OperationContext&, PlugChange);
    sessions::Task<sessions::OperationResult> restart(sessions::OperationContext&, Restart);
    sessions::Task<sessions::OperationResult> builtInDefault(sessions::OperationContext&, machine::ModelId,
                                                             BuildOrigin);

    // The ROM text for this product and the models the host draws.
    roms::TextFor romsText() const;

    StartupSetup setup_;
    bool started_ = false;
    bool lastModelWarned_ = false;   // a failed write of [startup] last-model, once per run
    bool keepLastModel_ = false;     // the start's machine stands in for a model that cannot run
    bool startEnded_ = false;        // the start's operation has ended
};

} // namespace calcu::startup
