#pragma once
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "DisplayFont1403.hpp"
#include "PresetRules1403.hpp"
#include "Product1403.hpp"
#include "app/devices/DeviceLibrary.hpp"
#include "app/SharpPresetRules.hpp"
#include "app/SharpProductMachines.hpp"
#include "debugger/AttachKeys.hpp"
#include "debugger/TraceSession.hpp"
#include "harness/DisplayText.hpp"
#include "machine/Catalogue.hpp"
#include "presets/ProductRules.hpp"
#include "roms/Bundle.hpp"
#include "roms/Lookup.hpp"
#include "shell/DotMatrixLayout.hpp"
#include "shell/FaceplateLayout.hpp"
#include "startup/ProductMachines.hpp"
#include "typing/TypingPart.hpp"

// ── The product's two families of machines as one ───────────────────────
//
// Calc-U-1600 has the PC-1500, PC-1500A and PC-1600 (core/, and the Sharp…
// files beside this one) and the SC61860 machines (sc61860/).
// Neither family knows the other. What the library asks a product by model
// is passed on here to the family of the model, and what it asks once is
// both families' lists joined; the app part, the shell's data and the
// harness take these.

namespace cu1600 {

// Whether the model is one of sc61860/.
bool isSc61860(const calcu::machine::ModelId&);

// Drawn: the models with a faceplate, a GUI's. All: those without one too,
// the harness's.
enum class Models { Drawn, All };

// The models of both families, the PC-1500's first, and their peripherals
// (without the module definitions and RAM cards, which come from files). The
// host drive is one peripheral that fits both; its ROM is the PC-1600's, the
// SC61860 machines have the drive's commands in their own.
const calcu::machine::Catalogue& familiesCatalogue(Models);

// The one ROM lookup over the files of both families; a model runs when its
// own files are good.
calcu::roms::LookupResult lookUpRoms(const calcu::roms::Bundle&, Models);

// The debugger's keys by model (`bank` is the PC-1600's page bank or the
// SC61860's ROM bank). `model` takes every model with each of them. For no
// model or an unknown one: the PC-1500's.
calcu::debugger::attach::TablesOf familyAttachKeys();

// The trace recorder of the machine's family; the button's file is named
// after the model: "PC-1403H" gives CALCU1403H_TRACE.bin.
std::unique_ptr<calcu::debugger::TraceRecorder> makeTraceRecorder(calcu::machine::Machine&);

// The display as text, as the harness's `display-text` reads it; `font`: the
// SC61860 models' (c1403::displayFont of the ROM set).
calcu::harness::DisplayText familyDisplayText(calcu::machine::Machine&, const calcu::machine::DisplayOutput&,
                                              const c1403::DisplayFont1403& font);

// What a GUI draws of a model: the faceplate's layout, its art's file name
// (Qt's :/faceplates/, the Web's img/) and its LCD's layout. An unknown
// model's, or that of one without a faceplate: the PC-1500A's.
const calcu::shell::FaceplateLayout& faceplateLayout(const calcu::machine::ModelId&);
const char* faceplateArt(const calcu::machine::ModelId&);
const calcu::shell::DotMatrixLayout& lcdLayout(const calcu::machine::ModelId&);

// The real display's size, for a picture at its scale; none where it is not
// known: the model has no Copy Screen.
std::optional<ScreenSizeMm> screenSize(const calcu::machine::ModelId&);

class FamilyMachines final : public calcu::startup::ProductMachines {
public:
    // `catalogue` outlives this; `hostDriveRom` may be null.
    FamilyMachines(const calcu::machine::Catalogue& catalogue,
                   std::shared_ptr<const std::vector<std::uint8_t>> hostDriveRom, DeviceLibrary* devices = nullptr);

    const calcu::machine::Catalogue& catalogue() const override { return m_catalogue; }
    calcu::machine::MachineBuilder& builder() override { return m_builder; }
    calcu::startup::MachinePlan builtInDefault(const calcu::machine::ModelId&) override;
    calcu::pacing::PacingProfile pacingProfile(const calcu::machine::ModelId&) const override;
    int soundRate(const calcu::machine::ModelId&) const override;
    calcu::machine::Seconds readinessBound(const calcu::machine::ModelId&) const override;
    calcu::machine::PeripheralRequest carried(const calcu::machine::PlugEntry&, calcu::machine::Machine&) override;
    void addRoms(calcu::machine::PeripheralRequest&) const override;
    bool isPeripheralFile(const std::string& path) const override { return m_devices && isDeviceFile(path); }
    FromFile peripheralFromFile(const std::string& path) override;

private:
    class Builder final : public calcu::machine::MachineBuilder {
    public:
        explicit Builder(FamilyMachines& of) : m_of(of) {}
        calcu::machine::BuildResult build(const calcu::machine::BuildRequest&, const calcu::machine::Catalogue&) override;

    private:
        FamilyMachines& m_of;
    };
    calcu::startup::ProductMachines& of(const calcu::machine::ModelId&);
    const calcu::startup::ProductMachines& of(const calcu::machine::ModelId&) const;

    const calcu::machine::Catalogue& m_catalogue;
    SharpProductMachines m_sharp;
    c1403::Machines1403 m_sc61860;
    DeviceLibrary* m_devices;   // may be null
    Builder m_builder{*this};
};

// The profiles and keyboard maps of every model.
const calcu::typing::TypingProduct& familyTyping();

class FamilyPresetRules final : public calcu::presets::ProductRules {
public:
    // `font` outlives the rules (the SC61860 models' `expect:`).
    explicit FamilyPresetRules(const c1403::DisplayFont1403& font) : m_sc61860(font) {}
    std::string_view productName() const override { return m_sharp.productName(); }
    calcu::presets::ModelRules& forModel(const calcu::machine::ModelId&) override;
    void addKeywords(calcu::presets::Vocabulary&) override;

private:
    SharpPresetRules m_sharp;
    c1403::PresetRules1403 m_sc61860;
};

} // namespace cu1600
