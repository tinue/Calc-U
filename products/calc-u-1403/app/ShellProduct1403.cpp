#include "ShellProduct1403.hpp"

#include <utility>
#include <vector>

#include "Faceplate1403Layout.hpp"
#include "LcdLayout1403.hpp"
#include "Machine/Catalogue1403.hpp"
#include "Machine/RamCard.hpp"
#include "media/Cassette.hpp"
#include "media/Floppy.hpp"
#include "Product1403.hpp"
#include "media/HostDrive.hpp"

namespace c1403 {

namespace shell = calcu::shell;

shell::ShellProduct shellProduct(std::string version, std::string build) {
    shell::ShellProduct p;
    p.name = std::string(kProductName);
    p.version = std::move(version);
    p.build = std::move(build);
    p.aboutLabel = "About " + p.name + "…";
    p.aboutLines = {"A Sharp PC-1403H, PC-1403, PC-1401, PC-1402 and PC-1360 pocket-computer emulator.",
                    "See LICENSE, NOTICE and THIRD-PARTY-NOTICES.md, shipped alongside this app, for licensing details."};
    p.aboutLinks = {{"GitHub", "https://github.com/tinue/Calc-U"}, {"Support", "https://github.com/tinue/Calc-U/issues"}};
    // What a preset can name: programs (.bas, .tap, .img, .bin) and disks (.yaml).
    shell::setModels(p, settingsDecl().models, ".bas,.tap,.img,.bin,.yaml");
    p.pasteText = true;
    // The PC-1360's RAM cards in its two module slots, each with its Name &
    // Save button after its picker.
    p.moduleSlotPinOuts = {kRamCardPinOut};
    p.nameAndSave.slotButtons = true;
    // The CE-140F's drives on the bar, on a phone too, named by their letters.
    p.mobileBarMedia = {calcu::media::kFloppyKind};
    // The CE-126P's cassette goes to More ▸ Peripherals ▸ on a phone.
    p.mediaPlaceLabels = {{kFloppyX, "X:"}, {kFloppyY, "Y:"}, {calcu::media::kCassettePlace, "Cassette:"}};
    p.nameAndSave.prompt = "Disk name:";
    p.nameAndSave.prompts = {{calcu::media::kCassetteWord, "Cassette name:"},   // as Calc-U-1600 asks
                             {kSlot1, "Card name:"},
                             {kSlot2, "Card name:"}};
    p.pinOutsOnPaper = {kPort11PrinterPinOut};   // the CE-126P's button over its paper
    // The program loader's files (app/Loader1403): BASIC as a listing, a
    // tape image or bare program lines; machine code bare or as a tape image.
    p.programSuffixes = std::vector<std::string>{".bas", ".tap", ".img", ".bin", ".asm"};
    // The host drive's items, there where the host hands over a folder.
    calcu::media::addHostDriveItems(p);
    return p;
}

namespace {

// Each model's art and the table of its layout group.
struct Faceplate {
    const char* model;
    const char* art;
    const shell::FaceplateLayout& (*layout)();
};

constexpr Faceplate kFaceplates[] = {
    {kPc1403H, "pc1403h.png", faceplate::pc1403Layout},
    {kPc1403, "pc1403.png", faceplate::pc1403Layout},
    {kPc1401, "pc1401.png", faceplate::pc1401Layout},
    {kPc1402, "pc1402.png", faceplate::pc1401Layout},
    {kPc1360, "pc1360.png", faceplate::pc1360Layout},
};

const Faceplate* faceplateOf(const calcu::machine::ModelId& model) {
    for (const Faceplate& f : kFaceplates)
        if (model.value == f.model) return &f;
    return nullptr;
}

} // namespace

const shell::FaceplateLayout* faceplateLayout(const calcu::machine::ModelId& model) {
    const Faceplate* f = faceplateOf(model);
    return f ? &f->layout() : nullptr;
}

const char* faceplateArt(const calcu::machine::ModelId& model) {
    const Faceplate* f = faceplateOf(model);
    return f ? f->art : nullptr;
}

shell::HitMap faceplateHitMap(const calcu::machine::ModelId& model) {
    const shell::FaceplateLayout* l = faceplateLayout(model);
    return l ? shell::hitMap(*l, kFaceplateHitDistance) : shell::HitMap{};
}

shell::DialogSpec settingsSpec(bool qt6) {
    std::vector<std::string> webKeys{"startup.model"};
    for (const std::string& k : shell::presetKeys(settingsDecl())) webKeys.push_back(k);
    webKeys.insert(webKeys.end(), {"sound.volume", "app-log.level"});
    shell::DialogSpec spec = shell::familySections(settingsDecl(), qt6 ? std::vector<std::string>{} : webKeys);
    if (qt6) spec.sections.push_back(shell::debuggerSection());   // the Web has no DAP server
    return spec;
}

calcu::sessions::Value faceplateMapValue(const calcu::machine::ModelId& model) {
    const shell::FaceplateLayout* l = faceplateLayout(model);
    const shell::DotMatrixLayout* lcd = lcd::layoutFor(model);
    if (!l || !lcd) return {};
    return shell::faceplateValue(model.value, *l, kFaceplateHitDistance, *lcd);
}

} // namespace c1403
