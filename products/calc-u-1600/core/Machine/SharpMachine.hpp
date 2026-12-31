#pragma once
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../Connector/DeviceCard.hpp"
#include "../Connector/ExpansionCard.hpp"
#include "../Connector/SystemBus.hpp"
#include "../Debug/SharpDebugging.hpp"
#include "Machine/PowerCycleSequence.hpp"
#include "Machine/SharpMediaPlaces.hpp"
#include "Machine/StateRecords.hpp"
#include "harness/MachineState.hpp"
#include "machine/Machine.hpp"
#include "machine/ProductData.hpp"
#include "peripherals/Controls.hpp"

// What the two Sharp machines share: the power cycle sequence, the keys,
// places and attach, the capability list. PC1500Machine and PC1600Machine
// fill in the model's part. Nothing above the core names any of these
// classes: they are reached as calcu::machine::Machine.
//
// Attach on a running machine: plugged() and the capabilities
// show the change at once; the bus changes at the off point of the power
// cycle that follows. On a machine that is
// switched off, or not yet started (just built), the change is made at
// once and nothing follows. A reset or cold boot makes a waiting change
// first.

namespace sharp {

// A module handed in with its card already built (the module bay's own
// instance, read from its file): PeripheralRequest::content. The card is
// taken out when the module is plugged in.
class ModuleCard final : public calcu::machine::ProductData {
public:
    explicit ModuleCard(std::unique_ptr<ExpansionCard> c) : card(std::move(c)) {}
    mutable std::unique_ptr<ExpansionCard> card;
};

// A ROM on the 60-pin connector: the content of a
// request for the peripheral bus-rom at the place bus-rom. `bank` (4-7, the
// PC-1600's system bus) or `address` (the PC-1500's connector or the
// PC-1600's LH5803 side) with ME1 and the PV/PU gates (-1: either).
class BusRomRequest final : public calcu::machine::ProductData {
public:
    std::vector<std::uint8_t> bytes;
    int bank = -1;
    std::uint16_t address = 0;
    bool me1 = false;
    int pv = -1;
    int pu = -1;
    std::string name;   // the file's name, shown in the inspector
};

// The bytes that replace a ROM module's ROM (`slot-N-rom:`):
// the content of a module request; the card is built from the module's
// definition with these bytes (moduleCardOf).
class SlotRomRequest final : public calcu::machine::ProductData {
public:
    explicit SlotRomRequest(std::vector<std::uint8_t> b) : bytes(std::move(b)) {}
    std::vector<std::uint8_t> bytes;
};

// The image of the `index`-th ROM entry of the request's variant, or nullptr.
const std::vector<std::uint8_t>* romImageOf(const calcu::machine::PeripheralRequest&,
                                            const calcu::machine::PeripheralDescriptor&, std::size_t index);
// The card of a module request: the one handed in (ModuleCard), or one
// built from the descriptor's module definition or its device; nullptr if
// none. `clockHz`: what a device counts its time in.
std::unique_ptr<ExpansionCard> moduleCardOf(const calcu::machine::PeripheralRequest&,
                                            const calcu::machine::PeripheralDescriptor&, std::uint32_t clockHz);

class SharpMachine : public calcu::machine::Machine, private PowerCycleSequence::Actions {
public:
    const calcu::machine::MachineDescriptor& descriptor() const override { return m_descriptor; }
    std::optional<calcu::machine::VariantId> variant() const override { return m_variant; }
    calcu::machine::Ticks advance(calcu::machine::Ticks atLeast) override;
    void reset() override;
    void powerCycle() override;
    void coldBoot() override;
    bool isKeyReady() const override { return !m_sequence.active() && coreKeyReady(); }
    calcu::machine::KeyCall keyDown(const calcu::machine::KeyId&) override;
    calcu::machine::KeyCall keyUp(const calcu::machine::KeyId&) override;
    calcu::machine::Plugged plugged() const override;
    std::vector<calcu::machine::CapabilityEntry> capabilities() const override;
    calcu::machine::Capability* capability(const calcu::machine::CapabilityId&) override;
    using calcu::machine::Machine::capability;
    std::vector<calcu::machine::DebugTargetId> debugTargets() const override { return m_descriptor.debugTargets; }
    // The model's debug targets; advance()
    // honours their Checks.
    calcu::machine::Debugging* debugging() override { return sharpDebugging(); }
    virtual SharpDebugging* sharpDebugging() = 0;

    // ---- The machine state ----
    // The records of the whole machine (StateRecords.hpp): the power cycle
    // under way, the write-protect switches, then the model's (the core's
    // parts, the serial ports' lines, the cassette place). Saving only
    // reads. A restore that does not fit puts the state from before back
    // and gives the reason; a state saved while a change waited for the
    // off point of a power cycle (an attach on a running machine) is
    // refused, since the change is not a part of the machine.
    std::vector<std::uint8_t> saveState() const;
    // Why the state cannot be saved now (a device without one), or none.
    std::optional<std::string> cannotSave() const;
    std::optional<std::string> restoreState(const std::vector<std::uint8_t>&);

protected:
    SharpMachine(calcu::machine::MachineDescriptor d, std::optional<calcu::machine::VariantId> v)
        : m_descriptor(std::move(d)), m_variant(std::move(v)),
          m_slotMedia{SlotModuleMedium([this] { return moduleNow(calcu::machine::PlaceName{"slot-1"}); }),
                      SlotModuleMedium([this] { return moduleNow(calcu::machine::PlaceName{"slot-2"}); })} {}

    // The machine-state capability, offered by the model on
    // its main processor.
    calcu::machine::Capability& stateCapability() { return m_stateKind; }
    // The model's records (saveState()).
    virtual void coreSaveState(StateWriter&) const = 0;
    virtual void coreRestoreState(StateReader&) = 0;

    // ---- The model's part ----
    virtual calcu::machine::Ticks runCore(calcu::machine::Ticks) = 0;   // the core's own path, all checks off
    virtual bool coreSwitchedOff() const = 0;
    virtual bool coreKeyReady() const = 0;
    virtual void coreKey(const std::string& keyId, bool down) = 0;   // a key of the matrix
    virtual void coreOnKey(bool down) = 0;
    virtual void coreReset() = 0;
    virtual void coreColdBoot() = 0;   // the machine's own memory empty
    // The card in a module slot, or nullptr.
    virtual ExpansionCard* moduleIn(const calcu::machine::PlaceName&) = 0;
    // The 60-pin connector, and the devices on every plug.
    virtual SystemBus& coreSystemBus() = 0;
    virtual DeviceSet& coreDevices() = 0;
    // The electrical change on the core.
    virtual void corePlug(const calcu::machine::PeripheralRequest&, const calcu::machine::PeripheralDescriptor&) = 0;
    virtual void coreUnplug(const calcu::machine::PlaceName&, const calcu::machine::PeripheralId&) = 0;
    // The capabilities of the model, present now (`plugged` is what plugged() gives).
    struct Offered {
        calcu::machine::CapabilityEntry entry;
        calcu::machine::Capability* capability;
    };
    virtual void offer(std::vector<Offered>& out, const std::vector<calcu::machine::PlugEntry>& plugged) = 0;
    // The rule of a product kind that is the model's own (CE-1600P with CE-158).
    virtual std::optional<std::string> modelRefusal(const calcu::machine::PeripheralRequest&,
                                                    const std::optional<calcu::machine::PeripheralId>&) const {
        return std::nullopt;
    }

    // ---- calcu::machine::Machine hooks (SharpPlaces.cpp) ----
    std::optional<std::string> productRefusal(const calcu::machine::PeripheralRequest&,
                                              const std::optional<calcu::machine::PeripheralId>&) const override;
    void plug(calcu::machine::PeripheralRequest, const calcu::machine::PeripheralDescriptor&,
              calcu::machine::TickRate) override;
    void unplug(const calcu::machine::PlacePath&, const calcu::machine::PeripheralId&) override;
    calcu::machine::AfterChange followsNow(const calcu::machine::PinOutDescriptor&) const override;

    // A peripheral plugged in at `place` now (by plugged()), or nullptr.
    const calcu::machine::PlugEntry* at(const char* place) const;
    // A capability owned by a component: ID "<component>/<kind>".
    static Offered byComponent(const char* component, calcu::machine::Capability& c);
    // A capability owned by the peripheral at `place`: ID "<place>/<kind>".
    static Offered byPeripheral(const calcu::machine::PlugEntry& e, calcu::machine::Capability& c);
    // One of several of a kind there (the media places): ID "<place>/<kind>/<name>".
    static Offered byPeripheral(const calcu::machine::PlugEntry& e, calcu::machine::Capability& c, const std::string& name);
    // The write-protect switch of the module at a slot, made
    // when the module is plugged in.
    calcu::peripherals::ControlTable* switchesAt(const calcu::machine::PlaceName&);

    // What a device counts its time in.
    std::uint32_t clockHz() const { return static_cast<std::uint32_t>(m_descriptor.tickRate); }

private:
    // The module in a slot as plugged() shows it: one that waits for the off
    // point already, one that waits to come out no longer.
    ExpansionCard* moduleNow(const calcu::machine::PlaceName&);
    // runCore(), or the debug targets' run while a check is on (it ends
    // early at a stop: stopPending()).
    calcu::machine::Ticks runChecked(calcu::machine::Ticks);
    bool stopPending();
    // The machine has run and is not switched off: a change waits for the
    // off point and a power cycle follows.
    bool running() const;
    void makeWaitingChanges();
    // A change reaches the core: a device on the 60-pin connector is plugged
    // here, everything else by the model.
    void plugNow(const calcu::machine::PeripheralRequest&, const calcu::machine::PeripheralDescriptor&);
    void unplugNow(const calcu::machine::PlaceName&, const calcu::machine::PeripheralId&);
    // The devices on the plugs now are the ones the core serves.
    void findDevices();
    void makeSwitches(const calcu::machine::PlaceName&, const std::vector<calcu::machine::SwitchPosition>&);

    // PowerCycleSequence::Actions
    void offKey(bool down) override { coreKey("off", down); }
    void onKey(bool down) override { coreOnKey(down); }
    bool switchedOff() const override { return coreSwitchedOff(); }
    void atOffPoint() override { makeWaitingChanges(); }

    const calcu::machine::MachineDescriptor m_descriptor;
    const std::optional<calcu::machine::VariantId> m_variant;
    PowerCycleSequence m_sequence;
    std::vector<calcu::machine::PlugEntry> m_plugged;   // what plugged() gives, by place
    std::vector<std::function<void()>> m_waiting;       // changes for the off point
    // The modules of the waiting changes, by slot (nullptr: one comes out).
    std::vector<std::pair<calcu::machine::PlaceName, ExpansionCard*>> m_waitingModules;
    std::vector<std::pair<calcu::machine::PlaceName, std::unique_ptr<calcu::peripherals::ControlTable>>> m_switches;
    std::unique_ptr<BusDeviceCard> m_busDevice;   // at the place bus-device
    // A battery-backed module in slot 1 or 2 is a module medium.
    SlotModuleMedium m_slotMedia[2];
    // The capabilities every Sharp machine offers besides the model's: the
    // write-protect switches and the module media.
    void offerCommon(std::vector<Offered>&);

    class StateKind final : public calcu::harness::MachineState {
    public:
        explicit StateKind(SharpMachine& m) : m_machine(m) {}
        std::vector<std::uint8_t> save() const override { return m_machine.saveState(); }
        std::optional<std::string> cannotSave() const override { return m_machine.cannotSave(); }
        std::optional<std::string> restore(const std::vector<std::uint8_t>& b) override { return m_machine.restoreState(b); }

    private:
        SharpMachine& m_machine;
    };
    StateKind m_stateKind{*this};
    template <class Io>
    void stateIo(Io& io);
};

} // namespace sharp
