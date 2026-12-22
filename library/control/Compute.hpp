#pragma once
#include "control/ControlRules.hpp"
#include "control/ControlState.hpp"
#include "machine/Catalogue.hpp"
#include "machine/Ids.hpp"
#include "machine/Machine.hpp"
#include "settings/SettingsFile.hpp"
#include <functional>
#include <optional>
#include <string>
#include <vector>

// The computation of the control state: a pure function of the running
// machine, the product's setup, whether an operation runs and the paper
// panel's last owner. Nothing is cached between computations; the caller
// carries the last owner, the session's topic sends only a change.
//
// The lists hold only what can run (ControlSetup::runs): a model, a variant
// of the running model, a peripheral or a variant of a peripheral that
// cannot run is left out, not shown disabled. What is in force is always
// listed. The one exception is a model of a group whose ROM files are
// missing: it is listed, unavailable, so that its group keeps its models.
//
// The models of the groups come first, group by group in the order of
// Catalogue::groups(), then the others in the catalogue's order.
//
// Availability, in this order: the first that applies gives the reason.
//   1. An operation runs: every entry but the models, `reset` and
//      `cold-boot` (they end the operation); the sentence
//      sessions::kAnotherOperationRuns, the refusal the command would get,
//      so the tooltip and the refusal read the same.
//   2. A rule says so; a refused place passes its reason to its empty
//      choice and to every peripheral and variant in it, so a frontend
//      need not combine two entries.
//   3. The machine says no: a peripheral or variant choice that is not what
//      is plugged in, asked as canAttach for a place with room and as
//      canReplace for a full one. A detach is never refused by the
//      machine.

namespace calcu::control {

// What can run in this session: with the ROM set and, for a model, in this
// host (startup::MachineControl::runnable answers them). Each null:
// everything.
struct Runnable {
    std::function<bool(const machine::ModelId&)> model;   // in at least one variant (or none)
    // Why a model that does not run is listed all the same (its ROM files
    // are missing); std::nullopt: it is left out. Null: every one is.
    std::function<std::optional<std::string>(const machine::ModelId&)> modelMissing;
    std::function<bool(const machine::ModelId&, const std::optional<machine::VariantId>&)> variant;
    std::function<bool(const machine::PeripheralId&, const std::optional<machine::VariantId>&)> peripheral;
};

struct ControlSetup {
    const machine::Catalogue* catalogue = nullptr;   // the product's, never null; read at each computation
    std::vector<machine::PeripheralId> printers;     // who can own the paper panel
    const ControlRules* rules = nullptr;             // the product's; null: none
    Runnable runs;
    const settings::SettingsFile* settings = nullptr;   // [default-model]; null: each group's most powerful model
};

// The printer that owned the paper panel last, at its place. With no
// printer plugged in it keeps the panel, not connected, while it fits a
// place of the running model, so its paper stays shown.
struct PaperOwner {
    machine::PlacePath place;
    machine::PeripheralId peripheral;
    bool operator==(const PaperOwner&) const = default;
};

ControlState computeControlState(const machine::Machine&, const ControlSetup&, bool operationRuns,
                                 const std::optional<PaperOwner>& lastOwner = std::nullopt);

} // namespace calcu::control
