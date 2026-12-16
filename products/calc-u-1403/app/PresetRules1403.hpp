#pragma once
#include <vector>

#include "DisplayFont1403.hpp"
#include "harness/DisplayText.hpp"
#include "machine/EmulatedTime.hpp"
#include "presets/ProductRules.hpp"

// Calc-U-1403's preset rules: idle is key readiness held for 1/3 s of
// emulated time, asked every 1/60 s; nothing is pressed after the build,
// but on the PC-1401 and PC-1402 the first section waits until the ROM's
// cold start is over (idle): it sets the BASIC pointers that a `program:`
// needs, where the PC-1403's stops at MEMORY ALL CLEAR O.K.? first;
// `screenshot:` gives no picture; `expect:` finds its text in the display
// read with the ROM's font (displayFont); the debugger's steps are
// undefined and the debug panel is not for these models (applies). The
// section `program:` is the library's, on the product's loader (Loader1403).

namespace c1403 {

class ModelRules1403 final : public calcu::presets::ModelRules {
public:
    // `ticksPerSecond`: the model's clock, which the idle sample counts in;
    // `waitColdStart`: the first section waits for the cold start's end.
    ModelRules1403(const DisplayFont1403& font, calcu::machine::TickRate ticksPerSecond, bool waitColdStart)
        : font_(&font), rate_(ticksPerSecond), waitColdStart_(waitColdStart) {}
    calcu::presets::IdleRule idle() const override;
    calcu::sessions::Task<calcu::presets::ItemResult> afterBuild(calcu::presets::RunContext&) override;
    std::optional<std::vector<std::uint8_t>> screenshot(calcu::machine::Machine&,
                                                        const calcu::machine::DisplayOutput&) override;
    calcu::presets::ExpectReading compare(calcu::machine::Machine&, const calcu::machine::DisplayOutput&,
                                          const calcu::presets::ExpectText&) override;
    calcu::presets::Applies applies(std::string_view keyword) const override;
    // Without `slot-1`, the PC-1360 has the built-in machine's card.
    void checkHeader(const calcu::presets::LoadPlan&, calcu::presets::ReadContext&) const override;

private:
    const DisplayFont1403* font_;
    calcu::machine::TickRate rate_;
    bool waitColdStart_;
};

// `font`: the display font of the run's ROM set; it outlives the rules.
class PresetRules1403 final : public calcu::presets::ProductRules {
public:
    explicit PresetRules1403(const DisplayFont1403& font);
    std::string_view productName() const override;
    // The same rules for every model, at its clock (Models1403).
    calcu::presets::ModelRules& forModel(const calcu::machine::ModelId&) override;
    // The header key `debug:` (a project preset's debugger settings, app/AttachKeys1403).
    void addKeywords(calcu::presets::Vocabulary&) override;

private:
    std::vector<ModelRules1403> rules_;   // in the order of models()
};

} // namespace c1403
