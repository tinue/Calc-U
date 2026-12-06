#include "machine/DebugTarget.hpp"

#include "machine/Names.hpp"

namespace calcu::machine {

namespace {

// The register and bit of `name` as <flag>F, in any case; false: no flag is called so.
bool flagOf(const TargetInfo& info, std::string_view name, std::size_t* reg, std::size_t* bit) {
    if (name.size() < 2 || (name.back() != 'f' && name.back() != 'F')) return false;
    const std::string_view flag = name.substr(0, name.size() - 1);
    for (std::size_t r = 0; r < info.registers.size(); ++r) {
        const std::vector<std::string>& flags = info.registers[r].flags;
        for (std::size_t b = 0; b < flags.size(); ++b)
            if (!flags[b].empty() && sameIgnoringCase(flags[b], flag)) {
                *reg = r;
                *bit = b;
                return true;
            }
    }
    return false;
}

} // namespace

bool DebugTarget::readRegisterNamed(std::string_view name, std::uint64_t* value) const {
    const TargetInfo& i = info();
    for (std::size_t r = 0; r < i.registers.size(); ++r)
        if (sameIgnoringCase(i.registers[r].name, name)) {
            *value = readRegister(r);
            return true;
        }
    std::size_t reg = 0, bit = 0;
    if (!flagOf(i, name, &reg, &bit)) return false;
    *value = (readRegister(reg) >> bit) & 1u;
    return true;
}

bool DebugTarget::writeRegisterNamed(std::string_view name, std::uint64_t value) {
    const TargetInfo& i = info();
    for (std::size_t r = 0; r < i.registers.size(); ++r)
        if (sameIgnoringCase(i.registers[r].name, name)) return writeRegister(r, value);
    std::size_t reg = 0, bit = 0;
    if (!flagOf(i, name, &reg, &bit)) return false;
    const std::uint64_t mask = std::uint64_t{1} << bit;
    const std::uint64_t now = readRegister(reg);
    return writeRegister(reg, value ? now | mask : now & ~mask);
}

} // namespace calcu::machine
