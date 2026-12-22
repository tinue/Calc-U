#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "machine/Catalogue.hpp"

// ── Calc-U-1600's data for opening a file ───────────────────────────────
//
// The library's open part (library/opening/) tells presets by their
// extensions and model line and media by their suffixes; what is left goes
// to the file kinds of the library's program loading, `basic-program` and
// `machine-code-program`, over the loader of
// the running model (app/SharpProgramLoader, sc61860's Loader1403).

namespace cu1600 {

// The product's preset extensions, one per model of `catalogue`, lower case.
std::vector<std::string> presetExtensions(const calcu::machine::Catalogue& catalogue);
// 1 MiB for a drop, Open With and the start argument (opening::outsideLimits).
inline constexpr std::uint64_t kMaxOpenBytes = 1u << 20;

} // namespace cu1600
