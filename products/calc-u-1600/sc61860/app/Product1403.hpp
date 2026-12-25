#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "DisplayFont1403.hpp"
#include "Machine/Catalogue1403.hpp"
#include "debugger/TraceSession.hpp"
#include "harness/DisplayText.hpp"
#include "machine/PiezoSampler.hpp"
#include "roms/Lookup.hpp"
#include "startup/ProductMachines.hpp"
#include "typing/KeyboardMap.hpp"
#include "typing/TypingPart.hpp"

// What the product's app layer asks of the SC61860 models: the machines,
// typing, the display font, the trace recorder. The
// product joins them with the PC-1500/1600's (the product's app/Families).

namespace c1403 {

// The displays' glyphs: the PC-140x's from the character generator in the
// PC-1403's bank 09 (PC-1403-Ref PC-140x/PC-140x-Display.md, character
// generator), else the PC-1401's BASIC ROM; the PC-1360's from its bank 1
// [ROM:pc1360/B1-1360.rom@418B], the PC-1350's from its BASIC ROM
// [ROM:pc1350/bas-1350.rom@808A].
DisplayFont1403 displayFont(const calcu::roms::RomSet*);

// The display as text, read with the model's font of `font` (the
// harness's, the preset rules', the Web tests'); none for a frame that is
// not the dot matrix.
std::optional<calcu::harness::DisplayText> readDisplay(const calcu::machine::DisplayOutput&,
                                                       const DisplayFont1403& font,
                                                       const calcu::machine::MachineDescriptor&);

// The machines. `catalogue` has these models, the bundled RAM cards among its
// peripherals (addRamCards), and outlives this.
class Machines1403 final : public calcu::startup::ProductMachines {
public:
    explicit Machines1403(const calcu::machine::Catalogue& catalogue) : catalogue_(catalogue) {}
    const calcu::machine::Catalogue& catalogue() const override { return catalogue_; }
    calcu::machine::MachineBuilder& builder() override;
    calcu::startup::MachinePlan builtInDefault(const calcu::machine::ModelId& m) override {
        return calcu::startup::MachinePlan{m, {}, {}, nullptr};
    }
    calcu::pacing::PacingProfile pacingProfile(const calcu::machine::ModelId&) const override { return {}; }
    int soundRate(const calcu::machine::ModelId&) const override { return calcu::machine::PiezoSampler::kDefaultSampleRate; }
    calcu::machine::Seconds readinessBound(const calcu::machine::ModelId&) const override {
        return calcu::machine::Seconds(5.0);
    }

private:
    const calcu::machine::Catalogue& catalogue_;
};

// The host's keys on the 1403's, as Calc-U-1600 maps them on the PC-1500
// where the keys match: Return and Enter ENTER, the arrows the cursor keys,
// Backspace ◀ (the PC-1475 BS, the others have no such key), Forward Delete the model's clear key,
// C·CE, CL or CLS (Shift: SHIFT, then it: CA), never its DEL, as CL on the PC-1600, Tab BASIC (RUN and PRO in turn, as the 1600's MODE), End SML
// (the PC-1403H, PC-1403, PC-1460, PC-1475 and PC-1360; the PC-1401, PC-1402 and PC-1421 have
// none), Shift+Page Up DEF, Page Up DEL and Page Down INS, which are SHIFT with ◀ and ▶ or keys of their own; Escape
// BRK. The PC-1360 and the PC-1350 have keys of their own for these: Tab MODE, Insert INS (the PC-1475 too)
// and Home CLS as Forward Delete. On the PC-1261 Tab is MODE too, which moves its slide switch between
// RUN and PRO, Shift+Tab SHIFT, MODE: RSV. A character goes as the typing profile types it (a letter, a digit,
// an operator on its own key; a shifted symbol SHIFT, then its key). A
// command modifier never types. A key held stays down; a 1403 key without
// a host key is the faceplate's only.
class KeyboardMap1403 final : public calcu::typing::KeyboardMap {
public:
    // The model's keys the map presses where models differ.
    struct Keys {
        const char* mode = "basic";   // changes the mode: BASIC, the PC-1360's, PC-1350's and PC-1261's MODE
        const char* clear = "cce";    // C·CE, the PC-1360's and PC-1350's CLS
        const char* back = "left";    // deletes to the left: ◀, or the PC-1475's BS
        bool sml = true;              // an SML key
        bool insDel = false;          // INS and DEL keys (the PC-1360, the PC-1350, the PC-1475)
        bool home = false;            // Home is the clear key too (the PC-1360, the PC-1350)
        bool shiftMode = false;       // SHIFT MODE goes to RSV (the PC-1261)
    };
    KeyboardMap1403(const calcu::typing::TypingProfile& profile, Keys keys) : profile_(&profile), keys_(keys) {}
    std::optional<calcu::typing::Mapped> map(const calcu::typing::HostKeyEvent&) const override;

private:
    const calcu::typing::TypingProfile* profile_;
    Keys keys_;
};

// A profile and a keyboard map per model, at its clock and on its keys
// (Models1403).
class Typing1403 final : public calcu::typing::TypingProduct {
public:
    Typing1403();
    Typing1403(const Typing1403&) = delete;
    Typing1403& operator=(const Typing1403&) = delete;
    const calcu::typing::TypingProfile* profile(const calcu::machine::ModelId& m) const override;
    const calcu::typing::KeyboardMap* keyboardMap(const calcu::machine::ModelId& m) const override;
    bool typesText() const override { return true; }

private:
    struct Entry {
        Entry(const Model1403& m);
        std::string model;
        calcu::typing::TypingProfile profile;
        KeyboardMap1403 map;
    };
    const Entry* entry(const calcu::machine::ModelId& m) const;
    std::vector<std::unique_ptr<Entry>> entries_;   // the map points at its entry's profile
};

// The machine's trace records into the library's trace file, the button's
// file named `buttonFile`; nullptr for a machine without them.
std::unique_ptr<calcu::debugger::TraceRecorder> makeTraceRecorder1403(calcu::machine::Machine&, std::string buttonFile);

} // namespace c1403
