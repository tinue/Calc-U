#include "control/ControlPart.hpp"
#include <memory>

namespace calcu::control {

void ControlPart::attach(sessions::SessionSetup& s) { topic_ = &s.stateTopic(kControlStateTopic); }

void ControlPart::beforeFlush(sessions::SessionContext& c) {
    const machine::Machine* m = c.machine();
    if (!m || !topic_) return;   // no machine: nothing is set, nothing is sent
    auto state = std::make_shared<ControlState>(computeControlState(*m, setup_, c.busy()));
    for (PanelEntry& p : state->panels) {
        if (p.kind != kPaperPanel) continue;
        if (p.owner && p.ownerPlace) {
            lastOwner_ = std::pair{*p.ownerPlace, *p.owner};
        } else if (lastOwner_) {
            bool fits = false;
            for (const PlaceEntry& place : state->places)
                for (const PeripheralChoice& f : place.fitting) fits = fits || f.id == lastOwner_->second;
            if (fits) {
                p.ownerPlace = lastOwner_->first;
                p.owner = lastOwner_->second;
            }
        }
    }
    topic_->set(std::move(state));
}

} // namespace calcu::control
