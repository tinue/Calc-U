#include "machine/Names.hpp"

namespace calcu::machine {

std::string lowerAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return out;
}

bool sameIgnoringCase(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    return lowerAscii(a) == lowerAscii(b);
}

const MachineDescriptor* modelNamed(const Catalogue& cat, std::string_view name) {
    for (const auto& m : cat.models())
        if (sameIgnoringCase(m.model.value, name)) return &m;
    return nullptr;
}

const PeripheralDescriptor* peripheralNamed(const Catalogue& cat, std::string_view name) {
    for (const auto& p : cat.peripherals())
        if (sameIgnoringCase(p.id.value, name)) return &p;
    return nullptr;
}

std::optional<VariantId> variantNamed(const std::vector<VariantDescriptor>& vs, std::string_view name) {
    for (const auto& v : vs)
        if (sameIgnoringCase(v.id.value, name)) return v.id;
    return std::nullopt;
}

std::string listText(const std::vector<std::string>& items) {
    std::string s;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i) s += i + 1 == items.size() ? " and " : ", ";
        s += items[i];
    }
    return s;
}

std::string commaList(const std::vector<std::string>& items) {
    std::string s;
    for (const std::string& i : items) s += (s.empty() ? "" : ", ") + i;
    return s;
}

} // namespace calcu::machine
