#include "control/ControlPart.hpp"
#include <memory>

namespace calcu::control {

void ControlPart::attach(sessions::SessionSetup& s) { topic_ = &s.stateTopic(kControlStateTopic); }

void ControlPart::beforeFlush(sessions::SessionContext& c) {
    const machine::Machine* m = c.machine();
    if (!m || !topic_) return;   // no machine: nothing is set, nothing is sent
    auto state = std::make_shared<ControlState>(computeControlState(*m, setup_, c.busy(), lastOwner_));
    for (const PanelEntry& p : state->panels)
        if (p.kind == kPaperPanel && p.connected && p.owner && p.ownerPlace) lastOwner_ = PaperOwner{*p.ownerPlace, *p.owner};
    topic_->set(std::move(state));
}

} // namespace calcu::control
