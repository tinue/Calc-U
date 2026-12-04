#include "Machine/SharpMediaPlaces.hpp"

#include <string>

#include "../Connector/SoftwareDefinedCard.hpp"

namespace sharp {

using calcu::media::Content;

bool ModuleContent::writeProtected() const {
    for (const Region& r : definition.regions)
        for (std::uint32_t b = 0; b < r.banking.bankCount; ++b)
            if (r.contentForBank(b).hasWriteProtect && r.contentForBank(b).writeProtected) return true;
    return false;
}

MemoryCardDefinition definitionWithContent(const MemoryCardDefinition& def, const std::vector<std::uint8_t>& image,
                                           bool writeProtected) {
    MemoryCardDefinition out = def;
    std::size_t offset = 0;
    for (Region& r : out.regions) {
        const std::uint32_t banks = r.banking.bankCount ? r.banking.bankCount : 1;
        const std::size_t size = r.banking.bankSize ? r.banking.bankSize : r.capacity;
        for (std::uint32_t b = 0; b < banks; ++b) {
            const std::size_t from = offset + std::size_t(b) * size;
            if (from + size > image.size()) break;
            r.initialContentByBank[b] = std::vector<std::uint8_t>(image.begin() + static_cast<std::ptrdiff_t>(from),
                                                                  image.begin() + static_cast<std::ptrdiff_t>(from + size));
        }
        offset += r.capacity;
        if (r.content.hasWriteProtect) r.content.writeProtected = writeProtected;
        for (BankContentRange& c : r.contentByBank)
            if (c.content.hasWriteProtect) c.content.writeProtected = writeProtected;
    }
    return out;
}

// ── A battery-backed module ─────────────────────────────────────────────

namespace {

const SoftwareDefinedCard* batteryCard(const ExpansionCard* c) {
    const auto* sd = dynamic_cast<const SoftwareDefinedCard*>(c);
    return sd && sd->definition().battery ? sd : nullptr;
}

} // namespace

bool SlotModuleMedium::present() const { return batteryCard(m_card()) != nullptr; }

Content SlotModuleMedium::content() const {
    const SoftwareDefinedCard* sd = batteryCard(m_card());
    if (!sd) return nullptr;
    return std::make_shared<ModuleContent>(definitionWithContent(sd->definition(), sd->debugImage(), sd->writeProtected()));
}

std::uint64_t SlotModuleMedium::revision() const {
    const ExpansionCard* c = m_card();
    return c ? c->contentRevision() : 0;
}

} // namespace sharp
