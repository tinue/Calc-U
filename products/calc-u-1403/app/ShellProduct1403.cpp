#include "ShellProduct1403.hpp"

#include <utility>
#include <vector>

#include "Faceplate1403Layout.hpp"
#include "LcdLayout1403.hpp"
#include "Machine/Catalogue1403.hpp"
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
    p.aboutLines = {"A Sharp PC-1403H, PC-1403, PC-1401 and PC-1402 pocket-computer emulator.",
                    "See LICENSE, NOTICE and THIRD-PARTY-NOTICES.md, shipped alongside this app, for licensing details."};
    p.aboutLinks = {{"GitHub", "https://github.com/tinue/Calc-U"}, {"Support", "https://github.com/tinue/Calc-U/issues"}};
    p.presetFilter = "Presets (*.pc1403h *.pc1403 *.pc1401 *.pc1402)";
    // What a preset can name: programs (.bas, .tap, .img, .bin) and disks (.yaml).
    p.presetUploads = ".pc1403h,.pc1403,.pc1401,.pc1402,.bas,.tap,.img,.bin,.yaml";
    p.pasteText = true;
    // Short model names, so that a phone's bar fits; the menus keep the IDs.
    p.barModelLabels = {{kPc1403H, "1403H"}, {kPc1403, "1403"}, {kPc1401, "1401"}, {kPc1402, "1402"}};
    // The CE-140F's drives on the bar, on a phone too, named by their letters.
    p.mobileBarMedia = {calcu::media::kFloppyKind};
    // The CE-126P's cassette goes to More ▸ Peripherals ▸ on a phone.
    p.mediaPlaceLabels = {{kFloppyX, "X:"}, {kFloppyY, "Y:"}, {calcu::media::kCassettePlace, "Cassette:"}};
    p.nameAndSave.prompt = "Disk name:";
    p.nameAndSave.prompts = {{calcu::media::kCassetteWord, "Cassette name:"}};   // as Calc-U-1600 asks
    p.placesOnPaper = {kPrinterPlace};   // the CE-126P's button over its paper
    // The program loader's files (app/Loader1403): BASIC as a listing, a
    // tape image or bare program lines; machine code bare or as a tape image.
    p.programSuffixes = shell::ShellProduct::ProgramSuffixes{{".bas", ".tap", ".img"}, {".bin", ".tap"}};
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
    const std::vector<std::string> webKeys{"startup.model",   "preset.PC-1403H", "preset.PC-1403", "preset.PC-1401",
                                           "preset.PC-1402",  "sound.volume",    "app-log.level"};
    return shell::familySections(settingsDecl(), qt6 ? std::vector<std::string>{} : webKeys);
}

calcu::sessions::Value faceplateMapValue(const calcu::machine::ModelId& model) {
    const shell::FaceplateLayout* l = faceplateLayout(model);
    const shell::DotMatrixLayout* lcd = lcd::layoutFor(model);
    if (!l || !lcd) return {};
    return shell::faceplateValue(model.value, *l, kFaceplateHitDistance, *lcd);
}

} // namespace c1403
