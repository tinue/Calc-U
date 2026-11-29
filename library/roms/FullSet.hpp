#pragma once
#include "machine/Catalogue.hpp"
#include "machine/Descriptor.hpp"
#include "machine/Ids.hpp"
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

// The full set: every ROM file that any
// model, variant or peripheral of a product's catalogue needs, each once,
// with who needs it, and everyone who could need one.

namespace calcu::roms {

struct NeededBy {
    std::variant<machine::ModelId, machine::PeripheralId> who;
    std::optional<machine::VariantId> variant;   // std::nullopt: no variant
    bool operator==(const NeededBy&) const = default;
};

struct FullSetEntry {
    machine::RomEntry entry;
    std::vector<NeededBy> neededBy;
};

struct FullSet {
    std::vector<FullSetEntry> files;            // catalogue order, no file twice
    std::vector<std::string> catalogueErrors;   // file names two entries give in different forms
    // Every model and peripheral of the catalogue, one per variant (or one
    // without), in catalogue order, whether it needs a file or not; then
    // whoever only `extra` names. What can run is drawn from them.
    std::vector<NeededBy> users;
};

// Every RomEntry of every model, every variant of a model, every peripheral
// and every variant of a peripheral, in catalogue order. `extra`: entries
// outside the catalogue (Calc-U-1600's CE-502B module definition).
FullSet fullSet(const machine::Catalogue&, std::span<const FullSetEntry> extra = {});

// "TI-59", "PC-1600 (variant Old)".
std::string describe(const NeededBy&);

} // namespace calcu::roms
