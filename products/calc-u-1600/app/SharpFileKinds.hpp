#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "opening/OpenRequest.hpp"

// ── Calc-U-1600's data for opening a file ───────────────────────────────
//
// The library's open part (library/opening/) tells presets by their
// extensions and model line and media by their suffixes; what is left goes
// to the file kinds of the library's program loading, `basic-program` and
// `machine-code-program`, over the product's loader (app/SharpProgramLoader).

namespace cu1600 {

// The product's preset extensions, lower case.
std::vector<std::string> presetExtensions();
// 1 MiB for a drop, Open With and the start argument; none for
// the dialog and the harness.
inline constexpr std::uint64_t kMaxOpenBytes = 1u << 20;
std::map<calcu::opening::Way, std::uint64_t> openLimits();

} // namespace cu1600
