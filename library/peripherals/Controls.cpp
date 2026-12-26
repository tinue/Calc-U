#include "peripherals/Controls.hpp"
#include "machine/Names.hpp"
#include <utility>
#include <variant>

namespace calcu::peripherals {

namespace {

// The index of `position` (any case) in the slide's; the count if none.
std::size_t positionIndex(const ControlInfo& c, std::string_view position) {
    std::size_t i = 0;
    while (i < c.positions.size() && !machine::sameIgnoringCase(c.positions[i], position)) ++i;
    return i;
}

} // namespace

std::string positionOf(const ControlInfo& c) {
    switch (c.form) {
        case machine::ControlForm::Slide: return c.position;
        case machine::ControlForm::Switch: return c.on ? "on" : "off";
        case machine::ControlForm::Key: break;
    }
    return {};
}

ControlTable::ControlTable(std::vector<machine::ControlDescriptor> controls, OnChange onChange, OnMove onMove)
    : onChange_(std::move(onChange)), onMove_(std::move(onMove)) {
    for (auto& c : controls) {
        std::string label = c.label.empty() ? c.id.value : c.label;
        std::string shortLabel = c.shortLabel.empty() ? label : c.shortLabel;
        std::string first = c.positions.empty() ? std::string() : c.positions.front();
        controls_.push_back(Entry{ControlInfo{c.id, c.form, false, std::move(label), std::move(shortLabel),
                                              std::move(c.positions), std::move(first)}});
    }
}

std::vector<ControlInfo> ControlTable::list() const {
    std::vector<ControlInfo> out;
    out.reserve(controls_.size());
    for (const Entry& e : controls_) out.push_back(e.info);
    return out;
}

ControlCall ControlTable::change(const machine::ControlId& id, machine::ControlForm form, bool on) {
    for (auto& e : controls_) {
        ControlInfo& c = e.info;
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

void ControlTable::place(Entry& e, std::size_t position) {
    const std::size_t now = positionIndex(e.info, e.info.position);
    if (position != now) e.up = position > now;
    e.info.position = e.info.positions[position];
}

ControlCall ControlTable::move(const machine::ControlId& id, std::string_view position) {
    const bool step = machine::sameIgnoringCase(position, kStep);
    for (auto& e : controls_) {
        ControlInfo& c = e.info;
        if (c.id != id) continue;
        if (c.form == machine::ControlForm::Key) return ControlCall::WrongForm;
        if (c.form == machine::ControlForm::Switch) {
            const bool on = step ? !c.on : machine::sameIgnoringCase(position, "on");
            if (!step && !on && !machine::sameIgnoringCase(position, "off")) return ControlCall::UnknownPosition;
            return set(id, on);
        }
        const std::size_t count = c.positions.size(), now = positionIndex(c, c.position);
        std::size_t to = positionIndex(c, position);
        if (step && count > 1) {
            const bool up = now == 0 || (e.up && now + 1 < count);
            to = up ? now + 1 : now - 1;
        }
        if (to >= count) return ControlCall::UnknownPosition;
        if (to != now) {
            place(e, to);
            if (onMove_) onMove_(id, std::string(c.position));
        }
        return ControlCall::Done;
    }
    return ControlCall::UnknownControl;
}

void ControlTable::moved(const machine::ControlId& id, std::string_view position) {
    for (auto& e : controls_)
        if (e.info.id == id)
            if (const std::size_t i = positionIndex(e.info, position); i < e.info.positions.size()) place(e, i);
}

void ControlTable::restore(const std::vector<machine::SwitchPosition>& positions) {
    for (const auto& p : positions)
        for (auto& e : controls_)
            if (e.info.id == p.id && e.info.form == machine::ControlForm::Switch) e.info.on = p.on;
}

bool ControlTable::on(const machine::ControlId& id) const {
    for (const auto& e : controls_)
        if (e.info.id == id) return e.info.on;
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
