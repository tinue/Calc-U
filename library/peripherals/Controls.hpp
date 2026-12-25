#pragma once
#include "machine/Attach.hpp"
#include "machine/Capability.hpp"
#include "machine/Descriptor.hpp"
#include "machine/Machine.hpp"
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

// The generic kind controls: the keys and switches of a peripheral or component
// that are not machine keys. A control is named by its owner (the
// capability's) and its ID, unique within that owner. What a control does,
// and when, is its owner's. The machine's own controls (its descriptor's
// `controls`) are those of its components: one ID names one of them.

namespace calcu::peripherals {

// key: on = down; switch: on; slide: `position`, one of `positions`. The labels are the descriptor's, filled in:
// the ID where none is declared, the label where no short one is.
struct ControlInfo {
    machine::ControlId id;
    machine::ControlForm form;
    bool on = false;
    std::string label = {};
    std::string shortLabel = {};
    std::vector<std::string> positions = {};
    std::string position = {};
    bool operator==(const ControlInfo&) const = default;
};

// Where a switch or a slide is: a slide's position, a switch's "on" or
// "off"; empty for a key.
std::string positionOf(const ControlInfo&);

// Refused (all but Done): nothing changes. WrongForm is a switch pressed or
// a key set or moved.
enum class ControlCall { Done, UnknownControl, WrongForm, UnknownPosition };

// The position that asks for the next one (Controls::move).
inline constexpr std::string_view kStep = "step";

class Controls : public machine::Capability {
public:
    static constexpr machine::KindId kKind{"controls"};
    machine::KindId kind() const override { return kKind; }

    virtual std::vector<ControlInfo> list() const = 0;               // in the descriptor's order
    virtual ControlCall press(const machine::ControlId&) = 0;        // a key, at the current tick count
    virtual ControlCall release(const machine::ControlId&) = 0;
    virtual ControlCall set(const machine::ControlId&, bool on) = 0;  // a switch
    // A switch ("on", "off") or a slide to a position (any case), or with
    // kStep to the next one: a slide goes on in the direction it last moved
    // and turns at its ends.
    virtual ControlCall move(const machine::ControlId&, std::string_view position) = 0;
};

// A ready-made implementation for cores: the controls of a descriptor, all
// up and off at first. OnChange is the owner's reaction, called on every
// change of a key or a switch (not on a press of a key that is down);
// OnMove that of a slide, which starts at its first position.
class ControlTable final : public Controls {
public:
    using OnChange = std::function<void(const machine::ControlId&, bool on)>;
    using OnMove = std::function<void(const machine::ControlId&, const std::string& position)>;
    ControlTable(std::vector<machine::ControlDescriptor>, OnChange, OnMove = nullptr);

    std::vector<ControlInfo> list() const override;
    ControlCall press(const machine::ControlId& id) override { return change(id, machine::ControlForm::Key, true); }
    ControlCall release(const machine::ControlId& id) override { return change(id, machine::ControlForm::Key, false); }
    ControlCall set(const machine::ControlId& id, bool on) override {
        return change(id, machine::ControlForm::Switch, on);
    }
    ControlCall move(const machine::ControlId&, std::string_view position) override;

    // At plug: the switch positions of the request; without the owner's
    // reaction, since they are where the peripheral starts. Unknown IDs and
    // keys are ignored.
    void restore(const std::vector<machine::SwitchPosition>&);
    // A slide its owner has moved by other means (a key): where it is now,
    // without the owner's reaction. An unknown ID or position is ignored.
    void moved(const machine::ControlId&, std::string_view position);
    // The state of a control; false for an unknown ID.
    bool on(const machine::ControlId&) const;

private:
    ControlCall change(const machine::ControlId&, machine::ControlForm, bool on);

    // A control and, of a slide, the direction it last moved in: up the
    // positions or down.
    struct Entry {
        ControlInfo info;
        bool up = true;
    };
    static void place(Entry&, std::size_t position);

    std::vector<Entry> controls_;
    OnChange onChange_;
    OnMove onMove_;
};

// The controls an owner has in the machine now; empty if it has none. Reads
// a const machine.
std::vector<ControlInfo> controlsOf(const machine::Machine&, const machine::Owner&);
// The controls capability of an owner, or nullptr.
Controls* controlsCapability(machine::Machine&, const machine::Owner&);

// The machine's own controls: those of its components, in capability order;
// empty if it has none.
std::vector<ControlInfo> machineControlsOf(const machine::Machine&);
// The controls capability of the component that has the control `id`
// (matched in any case), or nullptr.
Controls* machineControl(machine::Machine&, std::string_view id);

} // namespace calcu::peripherals
