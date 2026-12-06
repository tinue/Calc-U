#include "debugger/Qualifier.hpp"

#include "machine/DebugTarget.hpp"

namespace calcu::debugger {

std::string Qualifier::describe() const {
    std::string s;
    for (const Field& f : fields) s += (s.empty() ? "" : ", ") + f.text;
    return s;
}

std::vector<std::string> Qualifier::wanted(const calcu::machine::TargetInfo& target) const {
    if (fields.empty()) return {};
    std::vector<std::string> out;
    for (const calcu::machine::QualifierField& q : target.offers.qualifier) {
        std::string value;
        for (const Field& f : fields)
            if (f.name == q.name) value = f.value;
        out.push_back(std::move(value));
    }
    return out;
}

bool Qualifier::fits(const calcu::machine::TargetInfo& target) const {
    for (const Field& f : fields) {
        bool known = false;
        for (const calcu::machine::QualifierField& q : target.offers.qualifier) known = known || q.name == f.name;
        if (!known) return false;
    }
    return true;
}

bool Qualifier::holds(const calcu::machine::DebugTarget& target, std::uint64_t address) const {
    if (!any()) return true;
    return fits(target.info()) && target.qualifierMatches(wanted(target.info()), address);
}

std::string Qualifier::refusedAt(const calcu::machine::DebugTarget& target, std::uint64_t address) const {
    if (!any() || !fits(target.info())) return {};
    return target.qualifierRefused(wanted(target.info()), address);
}

} // namespace calcu::debugger
