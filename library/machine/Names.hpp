#pragma once
#include "machine/Catalogue.hpp"
#include "machine/Descriptor.hpp"
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Names written by people (a preset, a harness command, a setting) matched
// with the catalogue's without regard to case; the catalogue's spelling
// back; names listed in a sentence. One set of these for every area.

namespace calcu::machine {

// The letters A to Z lowered; every other byte as it is (UTF-8 untouched,
// whatever the C locale).
std::string lowerAscii(std::string_view);
bool sameIgnoringCase(std::string_view, std::string_view);

const MachineDescriptor* modelNamed(const Catalogue&, std::string_view name);
const PeripheralDescriptor* peripheralNamed(const Catalogue&, std::string_view name);
std::optional<VariantId> variantNamed(const std::vector<VariantDescriptor>&, std::string_view name);

// "A", "A and B", "A, B and C"; empty for none.
std::string listText(const std::vector<std::string>& items);
// "A, B, C"; empty for none.
std::string commaList(const std::vector<std::string>& items);

} // namespace calcu::machine
