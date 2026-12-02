#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// ── Hex dumps, as the INSPECTOR's Dump ▾ views show memory ───────────────
//
// 16 bytes a row, an extra space after the eighth, then the printable ASCII
// (20H-7EH, '.' otherwise). Runs of rows made of 00H/FFH only fold into one
// "...." line, so a mostly empty area stays short; the first and last row
// are always shown, so the dump's bounds are visible.
//
//   C0C5: 00 0A 0B DE 22 48 49 22  0D FF 00 00 00 00 00 00  ...."HI"........
namespace calcu::formats {

/// `n` bytes from `data`, labelled from address `base`. `addrDigits` is 4
/// for a CPU address, 5 or 6 for an offset into a large module.
std::vector<std::string> hexDump(const std::uint8_t* data, std::size_t n, std::uint32_t base, int addrDigits = 4);

inline std::vector<std::string> hexDump(const std::vector<std::uint8_t>& bytes, std::uint32_t base, int addrDigits = 4) {
    return hexDump(bytes.data(), bytes.size(), base, addrDigits);
}

} // namespace calcu::formats
