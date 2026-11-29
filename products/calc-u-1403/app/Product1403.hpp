#pragma once
#include <memory>

#include "harness/DisplayText.hpp"
#include "parts/LibraryParts.hpp"
#include "roms/Bundle.hpp"
#include "roms/Lookup.hpp"
#include "settings/Declaration.hpp"
#include "startup/ProductMachines.hpp"
#include "typing/TypingPart.hpp"

// Calc-U-1403's app layer, as far as the headless harness needs it: the
// product's machines, typing, settings declaration, ROM lookup, trace
// recorder and the display font. The frontends come later and build on it.

namespace c1403 {

const calcu::settings::ProductDecl& settingsDecl();

// The ROM set from `bundle`, by RomPolicy::PerModel: a model whose files
// are all good runs.
calcu::roms::LookupResult lookUpRoms(const calcu::roms::Bundle& bundle);

// The display's glyphs, from the character generator in bank 09
// (PC-1403-Ref PC-140x/PC-140x-Display.md, character generator); empty
// without the set.
calcu::harness::GlyphFont displayFont(const calcu::roms::RomSet*);

class Machines1403 final : public calcu::startup::ProductMachines {
public:
    const calcu::machine::Catalogue& catalogue() const override;
    calcu::machine::MachineBuilder& builder() override;
    calcu::startup::MachinePlan builtInDefault(const calcu::machine::ModelId& m) override {
        return calcu::startup::MachinePlan{m, {}, {}, nullptr};
    }
    calcu::pacing::PacingProfile pacingProfile(const calcu::machine::ModelId&) const override { return {}; }
    int soundRate(const calcu::machine::ModelId&) const override { return 8000; }
    calcu::machine::Seconds readinessBound(const calcu::machine::ModelId&) const override {
        return calcu::machine::Seconds(5.0);
    }
};

class Typing1403 final : public calcu::typing::TypingProduct {
public:
    Typing1403();
    const calcu::typing::TypingProfile* profile(const calcu::machine::ModelId&) const override { return &profile_; }
    const calcu::typing::KeyboardMap* keyboardMap(const calcu::machine::ModelId&) const override { return nullptr; }
    bool typesText() const override { return true; }

private:
    calcu::typing::TypingProfile profile_;
};

calcu::debugger::DebuggerSetup debuggerSetup();

} // namespace c1403
