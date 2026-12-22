#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "DisplayFont1403.hpp"
#include "DriveLog1403.hpp"
#include "Loader1403.hpp"
#include "MediaKinds1403.hpp"
#include "PresetRules1403.hpp"
#include "Machine/Catalogue1403.hpp"
#include "harness/DisplayText.hpp"
#include "machine/PiezoSampler.hpp"
#include "media/Cassette.hpp"
#include "media/Floppy.hpp"
#include "parts/LibraryParts.hpp"
#include "roms/Bundle.hpp"
#include "roms/Lookup.hpp"
#include "settings/Declaration.hpp"
#include "settings/Paths.hpp"
#include "settings/SettingsFile.hpp"
#include "startup/ProductMachines.hpp"
#include "typing/KeyboardMap.hpp"
#include "typing/TypingPart.hpp"

// Calc-U-1403's app layer, as every host takes it: the product's machines,
// typing, settings declaration, ROM lookup, trace recorder, the display font
// and the library's parts on them (librarySetup: the harness's, and the
// GUI's in app/AppPart1403 on top).

namespace c1403 {

inline constexpr std::string_view kProductName = "Calc-U-1403";

const calcu::settings::ProductDecl& settingsDecl();

// [window] x / y / width / height: the main window's place and its size at
// first: the faceplate 900 wide (402 high), the bar and the panels' row
// below it.
inline constexpr long kDefaultWindowWidth = 900;
inline constexpr long kDefaultWindowHeight = 700;
// [folders] presets: the folder Load Preset… starts in.
inline constexpr const char* kPresetsFolder = "presets";
// 1 MiB for a drop, Open With and the start argument; none for the dialog
// and the harness.
inline constexpr std::uint64_t kMaxOpenBytes = 1u << 20;

// The ROM set from `bundle` for the models of `catalogue` (the GUIs' unless
// named), by RomPolicy::PerModel: a model whose files are all good runs.
calcu::roms::LookupResult lookUpRoms(const calcu::roms::Bundle& bundle,
                                     const calcu::machine::Catalogue& catalogue = c1403::catalogue());

// The displays' glyphs: the PC-140x's from the character generator in the
// PC-1403's bank 09 (PC-1403-Ref PC-140x/PC-140x-Display.md, character
// generator), else the PC-1401's BASIC ROM; the PC-1360's from its bank 1
// [ROM:pc1360/B1-1360.rom@418B].
DisplayFont1403 displayFont(const calcu::roms::RomSet*);

// The display as text, read with the model's font of `font` (the
// harness's, the preset rules', the Web tests'); none for a frame that is
// not the dot matrix.
std::optional<calcu::harness::DisplayText> readDisplay(const calcu::machine::DisplayOutput&,
                                                       const DisplayFont1403& font,
                                                       const calcu::machine::MachineDescriptor&);

// The models of `catalogue`: the GUIs' (catalogue()) or the harness's
// (harnessCatalogue()), in a copy that takes the bundled RAM cards.
class Machines1403 final : public calcu::startup::ProductMachines {
public:
    explicit Machines1403(const calcu::machine::Catalogue& catalogue = c1403::catalogue()) : catalogue_(catalogue) {}
    const calcu::machine::Catalogue& catalogue() const override { return catalogue_; }
    // Before anything uses the machines: the cards of `folder` (addRamCards).
    void takeRamCards(const std::string& folder) { addRamCards(catalogue_, folder); }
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
    calcu::machine::Catalogue catalogue_;
};

// The host's keys on the 1403's, as Calc-U-1600 maps them on the PC-1500
// where the keys match: Return and Enter ENTER, the arrows the cursor keys,
// Backspace ◀ (the 1403 has no BS key), Forward Delete C·CE (Shift: SHIFT,
// C·CE), Tab BASIC (RUN and PRO in turn, as the 1600's MODE), End SML
// (the PC-1403H, PC-1403 and PC-1360; the PC-1401, PC-1402 and PC-1421 have
// none), Shift+Page Up DEF, Page Up and Page Down SHIFT with ◀ and ▶; Escape
// BRK. The PC-1360 has keys of its own for these: Tab MODE, and with its INS
// and DEL keys Insert INS, Forward Delete DEL, Home CLS (Shift: SHIFT, CLS:
// CA). A character goes as the typing profile types it (a letter, a digit,
// an operator on its own key; a shifted symbol SHIFT, then its key). A
// command modifier never types. A key held stays down; a 1403 key without
// a host key is the faceplate's only.
class KeyboardMap1403 final : public calcu::typing::KeyboardMap {
public:
    // The model's keys the map presses where models differ.
    struct Keys {
        const char* mode = "basic";   // changes the mode: BASIC, the PC-1360's MODE
        const char* clear = "cce";    // C·CE, the PC-1360's CLS
        bool sml = true;              // an SML key
        bool insDel = false;          // INS and DEL keys (the PC-1360)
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

// What the library's parts take of Calc-U-1403 on every host; `font` is
// the display font of the host's ROM set, which the preset rules read.
struct ProductData1403 {
    explicit ProductData1403(const calcu::machine::Catalogue& catalogue = c1403::catalogue()) : machines(catalogue) {}
    Machines1403 machines;
    Typing1403 typing;
    Loader1403 loader;
    DisplayFont1403 font;
    PresetRules1403 rules{font};
    DriveLogPart1403 driveLog;   // a part of the product's own
    calcu::dap::DapProduct dap;  // the DAP server's product part (librarySetup; none on the Web)
    calcu::media::FloppyCodec floppyCodec{std::string(kProductName)};       // the CE-140F's disks
    calcu::media::CassetteCodec cassetteCodec{std::string(kProductName)};   // the CE-126P's tapes
    RamCardCodec ramCardCodec{std::string(kProductName)};                    // the PC-1360's cards
};

// The library's parts on the product's data, the host's settings and places
// and its ROM lookup: what every host has, the program loader and the DAP
// server (not on the Web) with it (the harness adds its hosting, a GUI its
// own, the models it draws and the bundle). `hostFolders`: the host hands over a folder (the host drive);
// `mediaFolder`: where the library's bundled media lie, the disks Blank and
// Formatted in floppies/, the tape Blank in cassettes/ (media::bundledFloppies,
// media::bundledCassettes); `cardsFolder`: the bundled RAM cards.
calcu::parts::LibraryPartsSetup librarySetup(ProductData1403&, calcu::settings::SettingsFile&,
                                             const calcu::settings::Paths&, calcu::roms::LookupResult roms,
                                             bool hostFolders, const std::string& mediaFolder,
                                             const std::string& cardsFolder);


} // namespace c1403
