#pragma once
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "app/SharpPresetKeys.hpp"
#include "presets/ProductRules.hpp"

// ── Calc-U-1600's preset rules ──────────────────────────────────────────
//
// What Calc-U-1600 tells the library's preset loader, per model: idle is
// key readiness held for 20 frames, asked every frame; after the build a
// PC-1500 or PC-1500A answers `NEW0? :CHECK` with CL, at most five times;
// `screenshot:` writes Copy Screen's picture; `expect:` finds its text in
// one line of the display read with the ROM's font; the markers of
// preset.md §7; the product's keywords (app/SharpPresetKeys).

namespace cu1600 {

class SharpModelRules final : public calcu::presets::ModelRules {
public:
    explicit SharpModelRules(std::string model) : m_model(std::move(model)) {}
    calcu::presets::IdleRule idle() const override;
    calcu::sessions::Task<calcu::presets::ItemResult> afterBuild(calcu::presets::RunContext&) override;
    std::optional<std::vector<std::uint8_t>> screenshot(calcu::machine::Machine&,
                                                        const calcu::machine::DisplayOutput&) override;
    calcu::presets::ExpectReading compare(calcu::machine::Machine&, const calcu::machine::DisplayOutput&,
                                          const calcu::presets::ExpectText&) override;
    calcu::presets::Applies applies(std::string_view keyword) const override;
    void checkHeader(const calcu::presets::LoadPlan&, calcu::presets::ReadContext&) const override;
    // A PC-1500's or PC-1500A's `.mem` in slot 1; a PC-1600's `.mem1` in
    // slot 1 and `.mem2` in slot 2.
    std::variant<std::vector<calcu::machine::PeripheralRequest>, std::string> placesFor(
        const calcu::presets::SourceModules&, const calcu::machine::Catalogue&) const override;

private:
    bool pc1600() const;
    std::string m_model;
};

class SharpPresetRules final : public calcu::presets::ProductRules {
public:
    std::string_view productName() const override { return "Calc-U-1600"; }
    // The hint of a refused preset (a user-visible sentence).
    calcu::presets::ModelRules& forModel(const calcu::machine::ModelId&) override;
    void addKeywords(calcu::presets::Vocabulary& v) override { addSharpKeywords(v); }

private:
    SharpModelRules m_pc1500{"PC-1500"}, m_pc1500a{"PC-1500A"}, m_pc1600{"PC-1600"};
};

// The module a source's `.mem` names (cuasm's dashless lower case:
// "ce163f"): the module definition whose module-name, lower case without
// dashes and spaces, is that name ("CE-163F", "superRAM r4"); "cus256" is the
// "256K custom". nullptr: none.
const calcu::machine::PeripheralDescriptor* moduleOfSource(const calcu::machine::Catalogue&, std::string_view name);

// The PNG of Copy Screen's picture of the display: the dot matrix,
// without the indicators, at the real display's size.
std::vector<std::uint8_t> screenPng(const calcu::machine::DisplayOutput&, bool pc1600);

} // namespace cu1600
