#pragma once
#include <cstdint>
#include <string>
#include <vector>

// ── Calc-U-1600's data for opening a file ───────────────────────────────
//
// The library's open part (library/opening/) tells presets by their
// extensions and model line and media by their suffixes; what is left goes
// to the file kinds of the library's program loading, `basic-program` and
// `machine-code-program`, over the product's loader (app/SharpProgramLoader).

namespace cu1600 {

// The product's preset extensions, lower case.
std::vector<std::string> presetExtensions();
// 1 MiB for a drop, Open With and the start argument (opening::outsideLimits).
inline constexpr std::uint64_t kMaxOpenBytes = 1u << 20;

} // namespace cu1600
