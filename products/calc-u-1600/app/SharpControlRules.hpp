#pragma once
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "control/Compute.hpp"
#include "control/ControlRules.hpp"
#include "machine/Catalogue.hpp"
#include "machine/Ids.hpp"
#include "machine/Machine.hpp"

// Calc-U-1600's side of the control state: the one rule of its own and its
// product entries. The rest of the control state is the library's generic
// entries, from the descriptors (one pin-out per 60-pin place).

namespace cu1600 {

// The product entries, each a value payload of the same kind.
inline constexpr const char* kCe158PrinterPanelEntry = "c1600.ce158-printer-panel";   // {shown}
inline constexpr const char* kCe1600pNextVariantEntry = "c1600.ce1600p-next-variant"; // {variant}, while unplugged
// The INSPECTOR's Module YAML: {enabled, reason}; disabled on a model without
// modules (the RAM cards of the PC-1360 are no modules).
inline constexpr const char* kModuleYamlEntry = "c1600.module-yaml";
inline constexpr const char* kNoModules = "This model has no memory modules.";

class SharpControlRules final : public calcu::control::ControlRules {
public:
    struct Inputs {
        std::function<std::string()> ce1600pNextVariant;  // "New" or "Old"
    };
    explicit SharpControlRules(Inputs in) : m_in(std::move(in)) {}

    void productEntries(const calcu::machine::Machine&, const calcu::control::ControlState&,
                        std::vector<calcu::control::ProductEntry>&) const override;

private:
    Inputs m_in;
};

} // namespace cu1600
