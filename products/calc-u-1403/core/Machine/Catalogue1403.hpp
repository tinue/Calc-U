#pragma once
#include "machine/Build.hpp"
#include "machine/Catalogue.hpp"

// Calc-U-1403's catalogue and builder. Models so far: PC-1403H (32 KB RAM),
// PC-1403 (8 KB RAM); the PC-1403H first, the fallback.

namespace c1403 {

inline constexpr const char* kPc1403H = "PC-1403H";
inline constexpr const char* kPc1403 = "PC-1403";

const calcu::machine::Catalogue& catalogue();

class Builder1403 final : public calcu::machine::MachineBuilder {
public:
    calcu::machine::BuildResult build(const calcu::machine::BuildRequest&, const calcu::machine::Catalogue&) override;
};

} // namespace c1403
