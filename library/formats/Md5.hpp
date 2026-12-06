#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// ── MD5 (RFC 1321) ───────────────────────────────────────────────────────
//
// The digest the ROM dumps are known by: their fetch scripts check it, and
// the published disassemblies name the dump they were made from by it. Not
// for anything that needs a secure hash.
namespace calcu::formats {

/// The digest of `n` bytes as 32 lower-case hex digits.
std::string md5Hex(const std::uint8_t* data, std::size_t n);
inline std::string md5Hex(const std::vector<std::uint8_t>& data) { return md5Hex(data.data(), data.size()); }

} // namespace calcu::formats
