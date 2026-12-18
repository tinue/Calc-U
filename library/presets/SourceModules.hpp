#pragma once
#include "machine/Attach.hpp"
#include "machine/Catalogue.hpp"
#include "machine/Ids.hpp"
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// The memory modules a program's source names, and the slots they go into.

namespace calcu::presets {

// cuasm's `.mem`, `.mem1` and `.mem2`, dashless lower case ("ce163f");
// empty: none. The debugger plugs them in on top of the preset it starts from.
struct SourceModules {
    std::string mem, mem1, mem2;
    bool empty() const { return mem.empty() && mem1.empty() && mem2.empty(); }
};

// The places and peripherals of the modules, or why they cannot be plugged
// in (a sentence).
using SourcePlaces = std::variant<std::vector<machine::PeripheralRequest>, std::string>;

// A directive a model takes and the place its module goes into.
struct SourceSlot {
    std::string SourceModules::*module;   // &SourceModules::mem1
    machine::PlaceName place;             // slot-1
};

// What a product's model gives to plug a source's modules in. `takes` empty:
// the model takes no memory module.
struct SourceSlots {
    std::string_view productName;   // for the refusals
    machine::ModelId model;
    std::span<const SourceSlot> takes;
    // The peripheral cuasm's name stands for; nullptr: the product has none.
    std::function<const machine::PeripheralDescriptor*(const machine::Catalogue&, std::string_view)> find;
};

// Refused: a directive the model does not take, a name the product does not
// know, a module that does not fit its slot.
SourcePlaces placesOfSource(const SourceModules&, const SourceSlots&, const machine::Catalogue&);

} // namespace calcu::presets
