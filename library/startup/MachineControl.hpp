#pragma once
#include "machine/Machine.hpp"
#include "roms/Lookup.hpp"
#include "roms/RomSet.hpp"
#include "sessions/Operation.hpp"
#include "sessions/SessionPart.hpp"
#include "startup/MachinePlan.hpp"
#include "startup/ProductMachines.hpp"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// Machine control: builds a plan into the session, changes a
// plug and runs what follows, runs the machine to key readiness, carries the
// plugs over to another variant, and keeps the last build. Single-threaded,
// on the session's thread; a machine changes only inside an operation.

namespace calcu::startup {

class MachineControl {
public:
    // Whether this host can draw a model: a GUI passes "has a faceplate".
    using HostDraws = std::function<bool(const machine::ModelId&)>;
    // The product's lookup: its set, what can run with it and the files
    // that are missing or bad; and what the host can draw (null: every
    // model, as a headless host).
    MachineControl(ProductMachines&, const roms::LookupResult&, HostDraws = {});
    // A set in which everything runs (the tests).
    MachineControl(ProductMachines&, std::shared_ptr<const roms::RomSet>);

    // Fills the ROM images from the RomSet, builds through
    // machine::build(catalogue, builder, request) and hands
    // the machine to the machine session with the model's profile and sound
    // rate. A model, variant or peripheral that cannot run with the set
    // (runnable()) is refused before the builder sees it;
    // the old machine is destroyed with its memory. Before that:
    // MachineSession::dropInput() and the commanded speed back to regular
    // (full speed does not carry over to a new machine; outside an operation
    // at once, else when it ends). A build that is refused changes nothing and gives the refusal.
    std::optional<BuildRefusal> build(sessions::SessionContext&, MachinePlan, BuildOrigin);
    // The plan and origin of the last build that succeeded.
    const std::optional<BuiltWith>& lastBuild() const { return lastBuild_; }
    // The request for a peripheral by place, ID and variant, from the
    // catalogue (no content: the peripheral's default), with what the product
    // adds to an attach (ProductMachines::attaching).
    machine::PeripheralRequest requestFor(const machine::PlacePath&, const machine::PeripheralId&,
                                          std::optional<machine::VariantId>) const;
    // The refusal the change would get, without it (canAttach,
    // Machine::canReplace); asked before an operation starts.
    std::optional<BuildRefusal> check(const machine::Machine&, const PlugChange&) const;
    // The change and what follows, inside an operation.
    // A change the machine refuses (not asked with check() first) fails the
    // operation with the machine's reason.
    sessions::Task<void> change(sessions::OperationContext&, PlugChange);
    // Runs pieces (OperationContext::runPiece; no finer wait)
    // until the machine reports key readiness, or until readinessBound(model)
    // of emulated time has run; then one log line, and the machine is left
    // as it is. True when it is ready.
    sessions::Task<bool> untilKeyReady(sessions::OperationContext&);
    // The plan of the running machine in another variant: carried()
    // for each plug of Machine::plugged() in place order; no content.
    MachinePlan variantPlan(machine::Machine&, machine::VariantId);
    // What a part (the media part) adds to the request
    // of a plug variantPlan carries over (a module medium's content), after
    // ProductMachines::carried, in the order added.
    using Carry = std::function<void(machine::PeripheralRequest&, const machine::PlugEntry&, machine::Machine&)>;
    void addCarry(Carry c) { carries_.push_back(std::move(c)); }
    // What a part (the host drive) gives the requests of a build, or the one
    // of an attach or replace, just before the machine gets them, whoever
    // asked for them. `running`: the machine they are plugged into; null at a
    // build. Not called by check().
    using Complete = std::function<void(std::vector<machine::PeripheralRequest>&, const machine::ModelId&,
                                        machine::Machine* running)>;
    void addComplete(Complete c) { completes_.push_back(std::move(c)); }

    ProductMachines& product() { return product_; }
    const ProductMachines& product() const { return product_; }
    // What can run in this session: a model the host draws with at least
    // one variant (or none) whose files are all good; a model in a variant
    // (std::nullopt: its default); a peripheral in a variant (std::nullopt:
    // its default) whose files are all good.
    bool runnable(const machine::ModelId&) const;
    bool runnable(const machine::ModelId&, const std::optional<machine::VariantId>&) const;
    bool runnable(const machine::PeripheralId&, const std::optional<machine::VariantId>&) const;
    // The models that can run, in catalogue order.
    std::vector<machine::ModelId> runnableModels() const;
    // The host draws the model (HostDraws; true without one).
    bool hostDraws(const machine::ModelId&) const;
    // The files that keep the model from running (in that variant;
    // std::nullopt: in any variant), as the lookup names them.
    std::vector<std::string> missingFiles(const machine::ModelId&,
                                          const std::optional<machine::VariantId>& = std::nullopt) const;
    // "The PC-1403 has no faceplate here." for a model the host
    // does not draw, else "The PC-1403 cannot run: A.bin is missing." ("… is
    // missing or bad." when a file of them is there but bad);
    // std::nullopt when it can run (std::nullopt variant: the model in any
    // variant).
    std::optional<std::string> cannotRun(const machine::ModelId&,
                                         const std::optional<machine::VariantId>& = std::nullopt) const;
    // The ROM set the machines are built from.
    const std::shared_ptr<const roms::RomSet>& romSet() const { return roms_; }
    // The lookup's files that are missing or bad (none with a full set).
    const roms::RomsMissing& romsMissing() const { return missing_; }
    // A build inside an operation asked for regular speed at its end.
    bool takeRegularSpeedDue() {
        const bool due = regularDue_;
        regularDue_ = false;
        return due;
    }

private:
    machine::PeripheralRequest withRoms(machine::PeripheralRequest) const;

    ProductMachines& product_;
    std::shared_ptr<const roms::RomSet> roms_;
    std::optional<roms::Runnable> runnable_;   // std::nullopt: everything runs
    roms::RomsMissing missing_;
    HostDraws hostDraws_;   // null: every model
    std::optional<BuiltWith> lastBuild_;
    bool regularDue_ = false;
    std::vector<Carry> carries_;
    std::vector<Complete> completes_;
};

} // namespace calcu::startup
