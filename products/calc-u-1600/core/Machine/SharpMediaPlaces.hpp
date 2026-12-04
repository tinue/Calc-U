#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../Connector/ExpansionCard.hpp"
#include "../Connector/MemoryCardDefinition.hpp"
#include "machine/ProductData.hpp"
#include "media/MediaPlace.hpp"

// Calc-U-1600's module media: a battery-backed module in a slot is a module
// medium (`calcu::media::ModuleMedium`). The cassette of a CE-150 or
// CE-1600P is the library's `calcu::media::CassettePlace` (media/Cassette),
// the CE-1600F's drive its `calcu::media::DiskPlace` (media/Floppy). The
// module's content is ModuleContent below, which the product's codec
// (app/SharpMediaKinds) reads from and writes to the files; the library
// carries it unread.

namespace sharp {

// A battery-backed module: its definition, whose initial content is the
// module's content (what its file holds, or the RAM as the machine left
// it). A module request may carry it; moduleCardOf builds the card from it.
class ModuleContent final : public calcu::machine::ProductData {
public:
    explicit ModuleContent(MemoryCardDefinition d) : definition(std::move(d)) {}
    MemoryCardDefinition definition;
    bool writeProtected() const;
};

// `def` with `image` (every region's backing store in definition order, as
// ExpansionCard::debugImage() gives it) as its initial content, and the
// write-protect switch in that position.
MemoryCardDefinition definitionWithContent(const MemoryCardDefinition& def, const std::vector<std::uint8_t>& image,
                                           bool writeProtected);

// A battery-backed module in a slot: its content and revision.
class SlotModuleMedium final : public calcu::media::ModuleMedium {
public:
    explicit SlotModuleMedium(std::function<const ExpansionCard*()> card) : m_card(std::move(card)) {}
    calcu::media::Content content() const override;
    std::uint64_t revision() const override;
    // A battery-backed software-defined module is in the slot now.
    bool present() const;

private:
    std::function<const ExpansionCard*()> m_card;
};

} // namespace sharp
