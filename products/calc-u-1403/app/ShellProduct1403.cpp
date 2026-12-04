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
    p.aboutLines = {"A Sharp PC-1403H and PC-1403 pocket-computer emulator.",
                    "See LICENSE, NOTICE and THIRD-PARTY-NOTICES.md, shipped alongside this app, for licensing details."};
    p.aboutLinks = {{"GitHub", "https://github.com/tinue/Calc-U"}, {"Support", "https://github.com/tinue/Calc-U/issues"}};
    p.presetFilter = "Presets (*.pc1403h *.pc1403)";
    // What a preset can name: programs (.bas, .tap, .img, .bin) and disks (.yaml).
    p.presetUploads = ".pc1403h,.pc1403,.bas,.tap,.img,.bin,.yaml";
    p.pasteText = true;
    // Short model names, so that a phone's bar fits; the menus keep the IDs.
    p.barModelLabels = {{kPc1403H, "1403H"}, {kPc1403, "1403"}};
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

const shell::FaceplateLayout* faceplateLayout(const calcu::machine::ModelId& model) {
    return model.value == kPc1403H || model.value == kPc1403 ? &faceplate::pc1403Layout() : nullptr;
}

shell::HitMap faceplateHitMap(const calcu::machine::ModelId& model) {
    const shell::FaceplateLayout* l = faceplateLayout(model);
    return l ? shell::hitMap(*l, kFaceplateHitDistance) : shell::HitMap{};
}

shell::DialogSpec settingsSpec(bool qt6) {
    const std::vector<std::string> webKeys{"startup.model", "preset.PC-1403H", "preset.PC-1403", "sound.volume", "app-log.level"};
    return shell::familySections(settingsDecl(), qt6 ? std::vector<std::string>{} : webKeys);
}

calcu::sessions::Value faceplateMapValue(const calcu::machine::ModelId& model) {
    const shell::FaceplateLayout* l = faceplateLayout(model);
    const shell::DotMatrixLayout* lcd = lcd::layoutFor(model);
    if (!l || !lcd) return {};
    return shell::faceplateValue(model.value, *l, kFaceplateHitDistance, *lcd);
}

} // namespace c1403
