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

// One hex byte pair ("4B") as its value; -1 when it is not two hex digits.
int hexBytePair(const std::string& pair);

// `bytes` in the canonical form: 16-byte rows, a run of whole uniform rows
// as one "XX..." line.
std::vector<std::string> formatAddressedHexLines(std::span<const std::uint8_t> bytes);

// The block of `blockLength` bytes the lines give; false with the reason.
bool parseAddressedHex(const std::string& text, std::uint32_t blockLength, std::vector<std::uint8_t>* out,
                       std::string* error);

} // namespace calcu::formats
