#include "app/SharpShellProduct.hpp"

#include <utility>
#include <vector>

#include "Machine/Catalogue1403.hpp"
#include "Machine/RamCard.hpp"
#include "Machine/SharpCatalogue.hpp"
#include "app/Families.hpp"
#include "app/Settings.hpp"
#include "app/SharpControlRules.hpp"
#include "debugger/RunState.hpp"
#include "media/Cassette.hpp"
#include "media/Floppy.hpp"
#include "media/HostDrive.hpp"
#include "sessions/LibraryTopics.hpp"
#include "shell/ValueForms.hpp"

namespace cu1600 {

namespace sessions = calcu::sessions;
namespace shell = calcu::shell;
using sessions::Value;

shell::ShellProduct shellProduct(std::string version, std::string build, bool withTrace) {
    shell::ShellProduct p;
    p.name = "Calc-U-1600";
    p.version = std::move(version);
    p.build = std::move(build);
    p.helpUrl = kHelpUrl;
    p.aboutLabel = "About Calc-U-1600…";
    p.aboutLines = {"An emulator of the Sharp PC-1500/1500A/1600, PC-1403H/1403, PC-1401/1402 and PC-1360 pocket computers.",
                    "See LICENSE, NOTICE and THIRD-PARTY-NOTICES.md, shipped alongside this app, for licensing details."};
    p.aboutLinks = {{"GitHub", "https://github.com/tinue/Calc-U"}, {"Support", "https://github.com/tinue/Calc-U/issues"}};
    p.variantLabels = {{sharp::kPC1500, "ROM Revision"}, {sharp::kPC1600, "ROM Version"}, {sharp::kCE1600P, "CE-1600P ROM"}};
    // What a preset can name: programs (.bas, .bbin, .bin, .tap, .img, a tape's
    // .wav), ROM files (.bin), module, RAM card, disk and cassette files (.yaml).
    shell::setModels(p, settingsDecl().models, ".bas,.bbin,.bin,.tap,.img,.wav,.yaml");
    p.copyScreen = true;
    for (const std::string& m : settingsDecl().models)
        if (!screenSize(calcu::machine::ModelId{m})) p.noCopyScreen[m] = kNoScreenSize;
    p.pasteText = true;
    p.moduleSlotPinOuts = {sharp::kPC1500SlotPinOut, sharp::kPC1600Slot1PinOut, sharp::kPC1600Slot2PinOut, c1403::kRamCardPinOut};
    // A bus ROM is plugged in by a preset only.
    p.placesWithoutControl = {sharp::kBusRomPlace};
    // The disk stays on a phone's bar (its own controls, the product's);
    // the cassette is chosen through More there.
    p.mobileBarMedia = {calcu::media::kFloppyKind};
    // The drives by their names in BASIC (Y: the CE-140F's second).
    p.mediaPlaceLabels = {{c1403::kFloppyX, "X:"}, {c1403::kFloppyY, "Y:"}, {calcu::media::kCassettePlace, "Cassette:"}};
    p.pinOutsOnPaper = {c1403::kPort11PrinterPinOut};   // the CE-126P's button over its paper
    // Name & Save of a module or RAM card (a button after each slot's picker), a disk
    // and a cassette.
    p.nameAndSave.slotButtons = true;
    p.nameAndSave.prompt = "Instance name:";
    p.nameAndSave.prompts = {{c1403::kFloppyX, "Disk name:"}, {c1403::kFloppyY, "Disk name:"}, {calcu::media::kCassetteWord, "Cassette name:"}};
    // The program loaders' files (app/SharpProgramLoader, sc61860's
    // Loader1403): BASIC as a listing or tokenized, machine code, and either
    // on a cassette's WAV or in a tape image.
    p.programSuffixes = std::vector<std::string>{".bas", ".bbin", ".tap", ".img", ".wav", ".bin", ".asm"};
    auto item = [](shell::MenuGroup g, const char* id, const char* label, const char* entry = "") {
        shell::ProductItem i;
        i.group = g;
        i.id = id;
        i.label = label;
        i.entry = entry;
        return i;
    };
    // The host drive needs a folder (File ▸ Host Drive…, there where the
    // host hands one over; the host adds the chooser).
    calcu::media::addHostDriveItems(p);
    if (withTrace) {
        // Trace: a toggle on the library's trace (the file is named after
        // the model, CALCU1600_TRACE.bin; the trace session limits and ends
        // it). Run Log: a choice of the session's log level; at Info the
        // log tells how a preset is carried out.
        shell::ProductItem trace = item(shell::MenuGroup::MachineEnd, kItemTrace, "Trace");
        trace.command = calcu::debugger::kTraceCommand;
        trace.args = Value::object({{"button", true}});
        trace.checkedBy = shell::ProductItem::Check{calcu::debugger::kTraceTopic, "running", Value(true),
                                                    Value::object({{"off", true}})};
        p.items.push_back(std::move(trace));
        shell::ProductItem log = item(shell::MenuGroup::MachineEnd, kItemLogLevel, "Run Log");
        auto level = [&](const char* id, const char* label, sessions::LogLevel l) {
            const std::string name(sessions::logLevelName(l));
            shell::ProductItem i = item(shell::MenuGroup::MachineEnd, id, label);
            i.command = sessions::kLogLevelCommand;
            i.args = Value::object({{"level", name}});
            i.checkedBy = shell::ProductItem::Check{sessions::kLogLevelTopic, "level", Value(name)};
            return i;
        };
        log.children = {level(kItemLogOff, "Off", sessions::LogLevel::Off),
                        level(kItemLogInfo, "Info (how presets run)", sessions::LogLevel::Info),
                        level(kItemLogDebug, "Debug", sessions::LogLevel::Debug)};
        p.items.push_back(std::move(log));
    }
    return p;
}

shell::DialogSpec settingsSpec(bool qt6, bool serialPorts) {
    using W = shell::DialogRow::Widget;
    std::vector<std::string> webKeys{"startup.model"};
    for (const std::string& k : shell::presetKeys(settingsDecl())) webKeys.push_back(k);
    webKeys.insert(webKeys.end(), {"sound.volume", "app-log.level"});
    shell::DialogSpec spec = shell::familySections(settingsDecl(), qt6 ? std::vector<std::string>{} : webKeys);
    if (!qt6) {
        spec.sections.push_back({"Storage", {{W::Note, "storage", "saved-media", kSavedMediaNote}}});
        return spec;
    }
    if (serialPorts) spec.sections.push_back({"Serial ports", {{W::Folder, "serial", "link-folder", "Link folder"}}});
    spec.sections.push_back(shell::debuggerSection());
    return spec;
}

shell::HitMap faceplateHitMap(const calcu::machine::ModelId& model) {
    return shell::hitMap(faceplateLayout(model), kFaceplateHitDistance);
}

Value faceplateMapValue(const calcu::machine::ModelId& model) {
    return shell::faceplateValue(model.value, faceplateLayout(model), kFaceplateHitDistance, lcdLayout(model));
}

} // namespace cu1600
