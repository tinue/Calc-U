#include "machine/DebugTarget.hpp"

#include "machine/Names.hpp"

#include <cstdlib>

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

std::optional<WriteSelect> DebugTarget::writeSelect(const std::vector<std::string>& wanted, std::uint64_t address) const {
    const TargetInfo& i = info();
    WriteSelect w;
    w.space = i.codeSpace;
    for (std::size_t f = 0; f < wanted.size(); ++f) {
        if (wanted[f].empty()) continue;
        if (f >= i.offers.qualifier.size() || i.offers.qualifier[f].name != "bank" || i.codeSpace >= i.spaces.size())
            return std::nullopt;
        const SpaceInfo& space = i.spaces[i.codeSpace];
        const BankWindow* window = nullptr;
        for (const BankWindow& b : space.banked)
            if (address >= b.first && address - b.first < b.count) window = &b;
        if (!window) return std::nullopt;
        bool named = false;
        for (const NamedBank& n : window->named)
            if (sameIgnoringCase(n.name, wanted[f])) {
                w.bank.bank = n.bank;
                w.bank.vbank = n.vbank;
                named = true;
            }
        if (named) continue;
        char* end = nullptr;
        const unsigned long long b = std::strtoull(wanted[f].c_str(), &end, 0);
        if (!end || *end != '\0' || b < window->firstBank || b - window->firstBank >= window->banks) return std::nullopt;
        for (const NamedBank& n : window->named)
            if (n.bank == b) return std::nullopt;   // that bank only by its names
        w.bank.bank = static_cast<std::uint32_t>(b);
    }
    return w;
}

} // namespace calcu::machine
