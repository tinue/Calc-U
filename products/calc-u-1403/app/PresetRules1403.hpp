#pragma once
#include "harness/DisplayText.hpp"
#include "presets/ProductRules.hpp"

// Calc-U-1403's preset rules: idle is key readiness held for 1/3 s of
// emulated time, asked every 1/60 s; nothing is pressed after the build;
// `screenshot:` has no picture yet; `expect:` finds its text in the display
// read with the ROM's font (displayFont); the markers of preset.md §7.

namespace c1403 {

class ModelRules1403 final : public calcu::presets::ModelRules {
public:
    explicit ModelRules1403(const calcu::harness::GlyphFont& font) : font_(&font) {}
    calcu::presets::IdleRule idle() const override;
    std::optional<std::vector<std::uint8_t>> screenshot(calcu::machine::Machine&,
                                                        const calcu::machine::DisplayOutput&) override;
    calcu::presets::ExpectReading compare(calcu::machine::Machine&, const calcu::machine::DisplayOutput&,
                                          const calcu::presets::ExpectText&) override;
    calcu::presets::Applies applies(std::string_view keyword) const override;

private:
    const calcu::harness::GlyphFont* font_;
};

// `font`: the display font of the run's ROM set; it outlives the rules.
class PresetRules1403 final : public calcu::presets::ProductRules {
public:
    explicit PresetRules1403(const calcu::harness::GlyphFont& font) : pc1403h_(font) {}
    std::string_view productName() const override { return "Calc-U-1403"; }
    calcu::presets::ModelRules& forModel(const calcu::machine::ModelId&) override { return pc1403h_; }

private:
    ModelRules1403 pc1403h_;
};

} // namespace c1403
