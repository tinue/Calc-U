#include "peripherals/Controls.hpp"
#include "machine/Names.hpp"
#include <variant>

namespace calcu::peripherals {

ControlTable::ControlTable(std::vector<machine::ControlDescriptor> controls, OnChange onChange)
    : onChange_(std::move(onChange)) {
    for (const auto& c : controls) {
        std::string label = c.label.empty() ? c.id.value : c.label;
        std::string shortLabel = c.shortLabel.empty() ? label : c.shortLabel;
        controls_.push_back(ControlInfo{c.id, c.form, false, std::move(label), std::move(shortLabel)});
    }
}

ControlCall ControlTable::change(const machine::ControlId& id, machine::ControlForm form, bool on) {
    for (auto& c : controls_) {
        if (c.id != id) continue;
        if (c.form != form) return ControlCall::WrongForm;
        if (c.on != on) {
            c.on = on;
            if (onChange_) onChange_(id, on);
        }
        return ControlCall::Done;
    }
    return ControlCall::UnknownControl;
}

void ControlTable::restore(const std::vector<machine::SwitchPosition>& positions) {
    for (const auto& p : positions)
        for (auto& c : controls_)
            if (c.id == p.id && c.form == machine::ControlForm::Switch) c.on = p.on;
}

bool ControlTable::on(const machine::ControlId& id) const {
    for (const auto& c : controls_)
        if (c.id == id) return c.on;
    return false;
}

Controls* controlsCapability(machine::Machine& m, const machine::Owner& owner) {
    for (const auto& e : m.capabilities(Controls::kKind))
        if (e.owner == owner) return machine::capabilityAs<Controls>(m, e.id);
    return nullptr;
}

std::vector<ControlInfo> machineControlsOf(const machine::Machine& m) {
    std::vector<ControlInfo> out;
    for (const auto& e : m.capabilities(Controls::kKind))
        if (std::holds_alternative<machine::ComponentOwner>(e.owner))
            if (const Controls* c = machine::capabilityAs<Controls>(m, e.id))
                for (auto& info : c->list()) out.push_back(std::move(info));
    return out;
}

Controls* machineControl(machine::Machine& m, std::string_view id) {
    for (const auto& e : m.capabilities(Controls::kKind)) {
        if (!std::holds_alternative<machine::ComponentOwner>(e.owner)) continue;
        Controls* c = machine::capabilityAs<Controls>(m, e.id);
        if (!c) continue;
        for (const auto& info : c->list())
            if (machine::sameIgnoringCase(info.id.value, id)) return c;
    }
    return nullptr;
}

std::vector<ControlInfo> controlsOf(const machine::Machine& m, const machine::Owner& owner) {
    for (const auto& e : m.capabilities(Controls::kKind))
        if (e.owner == owner)
            if (const Controls* c = machine::capabilityAs<Controls>(m, e.id)) return c->list();
    return {};
}

} // namespace calcu::peripherals
