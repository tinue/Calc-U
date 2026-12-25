#include "peripherals/PeripheralsPart.hpp"
#include "machine/Names.hpp"
#include "peripherals/Controls.hpp"
#include "peripherals/RealTimeClock.hpp"
#include "sessions/Args.hpp"
#include "sessions/LibraryTopics.hpp"
#include <cctype>

namespace calcu::peripherals {

namespace {

// Carries out `set-control` on the control `control` (any case) of the
// owner called `owner`: moves a switch or a slide to `position` when there
// is one, else sets the switch, or presses (`on`) or lets up the key.
sessions::CommandOutcome operate(Controls* controls, const std::string& owner, const std::string& control,
                                 const std::string& position, bool on) {
    if (controls)
        for (const auto& info : controls->list()) {
            if (!machine::sameIgnoringCase(info.id.value, control)) continue;
            if (info.form == machine::ControlForm::Slide && position.empty()) {
                std::string names;
                for (const std::string& p : info.positions) names += (names.empty() ? "" : ", ") + p;
                return sessions::Refused{"The control " + info.id.value + " of the " + owner + " takes a position: " + names + "."};
            }
            const ControlCall r = !position.empty()                           ? controls->move(info.id, position)
                                  : info.form == machine::ControlForm::Switch ? controls->set(info.id, on)
                                  : on                                        ? controls->press(info.id)
                                                                              : controls->release(info.id);
            if (r == ControlCall::Done) return sessions::Done{};
            if (!position.empty())
                return sessions::Refused{"The control " + info.id.value + " of the " + owner + " has no position " + position + "."};
        }
    return sessions::Refused{"The " + owner + " has no control " + control + "."};
}

} // namespace

PeripheralsPart::PeripheralsPart(HostLinkRules rules, std::optional<std::string> folder, HostLinkFactory factory)
    : links_(std::move(rules), std::move(folder), std::move(factory)) {}

void PeripheralsPart::attach(sessions::SessionSetup& s) {
    s.command(kSetControlCommand, [](const sessions::Value& args, sessions::SessionContext& c) -> sessions::CommandOutcome {
        machine::Machine* m = c.machine();
        if (!m) return sessions::Refused{sessions::kNoMachine};
        const std::string peripheral = sessions::textArg(args, "peripheral");
        const std::string place = sessions::textArg(args, "place");
        const std::string control = sessions::textArg(args, "control");
        const std::string position = sessions::textArg(args, "position");
        const bool on = sessions::flagArg(args, "on");
        // No peripheral: one of the machine's own controls.
        if (peripheral.empty()) return operate(machineControl(*m, control), m->model().value, control, position, on);
        // The plugged peripheral by its ID in any case, at the place when one is named.
        const machine::PlugEntry* at = nullptr;
        const machine::Plugged plugged = m->plugged();
        for (const auto& e : plugged.byPlace)
            if (machine::sameIgnoringCase(e.peripheral.value, peripheral) && (place.empty() || machine::placeText(e.place) == place)) {
                at = &e;
                break;
            }
        if (!at) return sessions::Refused{"No " + peripheral + " is plugged in."};
        Controls* controls = controlsCapability(*m, machine::PeripheralOwner{at->peripheral, at->place});
        if (!controls) return sessions::Refused{"The " + at->peripheral.value + " has no controls."};
        return operate(controls, at->peripheral.value, control, position, on);
    });
}

void PeripheralsPart::pump(sessions::SessionContext& c) {
    if (machine::Machine* m = c.machine()) links_.pump(*m);
    else links_.machineGone();
    reportLinkProblems(c);
}

// The links run without a session; their problems reach the app log here.
void PeripheralsPart::reportLinkProblems(sessions::SessionContext& c) {
    for (const std::string& p : links_.takeProblems()) c.appLog().warn(p);
}

void PeripheralsPart::beforeCall(sessions::SessionContext& c, pacing::WallTime) { pump(c); }

void PeripheralsPart::afterCall(sessions::SessionContext& c, pacing::WallTime) { pump(c); }

void PeripheralsPart::machineChanged(sessions::SessionContext& c) {
    machine::Machine* m = c.machine();
    if (!m) {
        links_.machineGone();
        return;
    }
    links_.machineChanged(*m);
    reportLinkProblems(c);
    setClocksFromHost(c);
}

void PeripheralsPart::operationEnded(sessions::SessionContext& c) { followHostClock(c); }

} // namespace calcu::peripherals
