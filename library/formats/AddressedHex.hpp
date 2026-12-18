#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <vector>

// `addressed-hex`, the byte blocks of the media and module files
// (docs/formats/README.md §1.1): lines "$XXXX: <up to 16 hex byte pairs>",
// or "$XXXX: XX..." for a byte that repeats up to the next line's address
// (or the block's end). The lines partition the block exactly.

namespace calcu::formats {

struct YamlNode;   // formats/Yaml.hpp

// One hex byte pair ("4B") as its value; -1 when it is not two hex digits.
int hexBytePair(const std::string& pair);

// `bytes` in the canonical form: 16-byte rows, a run of whole uniform rows
// as one "XX..." line.
std::vector<std::string> formatAddressedHexLines(std::span<const std::uint8_t> bytes);

// The block of `blockLength` bytes the lines give; false with the reason.
bool parseAddressedHex(const std::string& text, std::uint32_t blockLength, std::vector<std::uint8_t>* out,
                       std::string* error);

// The keys of such a block, `encoding: addressed-hex` and `bytes: |`, each
// line indented by `indent` spaces.
std::string addressedHexBlock(std::span<const std::uint8_t> bytes, int indent);

// The block's `blockLength` bytes from its mapping; false with the reason,
// `where` ("content: ") before it.
bool readAddressedHexBlock(const YamlNode& block, std::uint32_t blockLength, const std::string& where,
                           std::vector<std::uint8_t>* out, std::string* error);

} // namespace calcu::formats
