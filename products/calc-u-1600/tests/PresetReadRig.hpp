#pragma once
#include <filesystem>
#include <fstream>
#include <string>
#include <variant>

#include "../app/Families.hpp"
#include "../app/SharpMediaKinds.hpp"
#include "../app/SharpProgramLoader.hpp"
#include "Loader1403.hpp"
#include "MediaKinds1403.hpp"
#include "media/SourceTreeMedia.hpp"
#include "../core/Machine/SharpCatalogue.hpp"
#include "TempFolder.hpp"
#include "debugger/DebuggerPart.hpp"
#include "media/HostDrive.hpp"
#include "media/PresetMedia.hpp"
#include "opening/ProgramSection.hpp"
#include <memory>
#include "paper/PaperPart.hpp"
#include "presets/Reader.hpp"
#include "presets/Source.hpp"
#include "presets/Vocabulary.hpp"

// Reading a preset with Calc-U-1600's rules and the library's reader, as
// the product's PresetsPart does, without a machine: for what is checked
// when a preset is read. The preset's
// text and the files it names go into a temporary folder.

namespace presettest {

struct PresetReadRig {
    calcu::testing::TempFolder folder{"calcu1600-preset-read"};
    calcu::machine::Catalogue catalogue = cu1600::familiesCatalogue(cu1600::Models::All);
    c1403::DisplayFont1403 font;   // empty: nothing is read from a display here
    cu1600::FamilyPresetRules rules{font};
    cu1600::SharpProgramLoader programs;   // the section `program:`, by model
    c1403::Loader1403 programs1403;
    calcu::presets::Vocabulary vocabulary;
    std::unique_ptr<calcu::media::MediaPart> media;   // the media steps and the slot keys

    // `hostFolders`: the host can hand over a folder (the host drive).
    explicit PresetReadRig(bool hostFolders = true) {
        sharp::addModuleDefinitions(catalogue, "frontends/qt6/resources/cards");
        c1403::addRamCards(catalogue, "frontends/qt6/resources/cards");
        calcu::presets::addLibraryKeywords(vocabulary);
        rules.addKeywords(vocabulary);
        calcu::opening::addProgramSection(
            vocabulary, [this](const calcu::machine::ModelId& m) -> calcu::opening::ProgramLoader& {
                if (cu1600::isSc61860(m)) return programs1403;
                return programs;
            },
            nullptr);
        calcu::media::addHostDriveKey(vocabulary, hostFolders);
        calcu::media::MediaSetup ms;
        ms.kinds = cu1600::mediaKinds("frontends/qt6/resources/cards", catalogue, calcu::media::sourceTreeFloppies(),
                                     calcu::media::sourceTreeCassettes());
        ms.listing = cu1600::moduleListing();
        ms.catalogue = &catalogue;
        media = std::make_unique<calcu::media::MediaPart>(std::move(ms));
        calcu::media::addMediaToPresets(vocabulary, *media);
    }
    calcu::presets::ReadSetup setup() {
        return calcu::presets::ReadSetup{vocabulary, rules, catalogue, &cu1600::familyTyping()};
    }
    std::filesystem::path write(const std::string& name, const std::string& bytes) {
        const std::filesystem::path p = folder.path() / name;
        std::filesystem::create_directories(p.parent_path());
        std::ofstream out(p, std::ios::binary);
        out << bytes;
        return p;
    }
    // The plan, or the error's message.
    std::variant<calcu::presets::LoadPlan, calcu::presets::ReadError> read(const std::string& text,
                                                                            const std::string& name = "t.pc1600") {
        const auto source = calcu::presets::folderSource(write(name, text), {});
        return calcu::presets::readPreset(*source, setup());
    }
    // Without its folder.
    std::variant<calcu::presets::LoadPlan, calcu::presets::ReadError> readContent(const std::string& text) {
        const auto source = calcu::presets::contentSource(text, "dropped.pc1600", {});
        return calcu::presets::readPreset(*source, setup());
    }
    bool ok(const std::string& text, const std::string& name = "t.pc1600") {
        const auto r = read(text, name);
        if (const auto* e = std::get_if<calcu::presets::ReadError>(&r)) std::fprintf(stderr, "  read: %s\n", e->message.c_str());
        return std::holds_alternative<calcu::presets::LoadPlan>(r);
    }
    // The error's message ("" when the preset is read).
    std::string error(const std::string& text, const std::string& name = "t.pc1600") {
        const auto r = read(text, name);
        const auto* e = std::get_if<calcu::presets::ReadError>(&r);
        return e ? e->message : std::string();
    }
};

} // namespace presettest
