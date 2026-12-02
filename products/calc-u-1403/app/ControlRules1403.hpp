#pragma once
#include <optional>
#include <string>

#include "control/ControlRules.hpp"
#include "machine/Machine.hpp"

// Calc-U-1403's own rule of the control state: while the host drive is in
// beside the CE-140F, its folder is Y:, so no disk goes into the CE-140F's
// Y: (the disk already in stays, unreached until the host drive goes).

namespace c1403 {

class ControlRules1403 final : public calcu::control::ControlRules {
public:
    std::optional<std::string> unavailable(const calcu::control::EntryKey&, const calcu::machine::Machine&) const override;
};

} // namespace c1403
