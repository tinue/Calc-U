// models.json: the plain facts of every model of the catalogue, for what
// cannot read C++ (tools/gen_models.py writes the packaging lists, the Web's
// art tables and the help's tables of it). This test compares the file with
// the catalogue; CALCU1600_MODELS_JSON=1 writes it anew.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../app/Families.hpp"
#include "../app/Settings.hpp"
#include "EveryModel.hpp"
#include "Machine/Models1403.hpp"
#include "Machine/RamCard.hpp"
#include "TestHarness.hpp"
#include "machine/Names.hpp"
#include "settings/Declaration.hpp"
#include "testing/Files.hpp"

namespace {

using namespace calcu::machine;

constexpr const char* kFile = "models.json";

std::string quoted(const std::string& s) { return "\"" + s + "\""; }   // names and file names: nothing to escape

std::string list(const std::vector<std::string>& items) {
    std::vector<std::string> out;
    for (const std::string& i : items) out.push_back(quoted(i));
    return "[" + commaList(out) + "]";
}

std::string modelsJson() {
    std::ostringstream out;
    out << "{\n  \"writtenBy\": \"CalcU1600CoreTests with CALCU1600_MODELS_JSON=1; do not edit\",\n  \"models\": [";
    bool first = true;
    for (const MachineDescriptor& d : cu1600::familiesCatalogue(cu1600::Models::Drawn).models()) {
        const c1403::Model1403* sc = c1403::modelOf(d.model.value);
        const calcu::shell::FaceplateLayout& face = cu1600::faceplateLayout(d.model);
        // The art, and every further picture the faceplate takes: the switches' overlays, the lit segments.
        std::vector<std::string> pictures{cu1600::faceplateArt(d.model)};
        for (std::size_t s = 0; s < face.switchCount; ++s)
            for (std::size_t p = 0; p < face.switches[s].positionCount; ++p)
                if (const char* o = face.switches[s].positions[p].overlay) pictures.emplace_back(o);
        if (const std::string& art = cu1600::lcdLayout(d.model).art; !art.empty()) pictures.push_back(art);
        std::vector<std::string> versions;
        for (const VariantDescriptor& v : d.variants) versions.push_back(v.id.value);
        const auto& dots = std::get<DotMatrixGeometry>(d.display.geometry);

        out << (first ? "\n" : ",\n") << "    { \"id\": " << quoted(d.model.value) << ", \"family\": "
            << quoted(sc ? "SC61860" : "PC-1500") << ", \"group\": " << quoted(d.group.value);
        if (!d.regionalOf.value.empty()) out << ", \"exportModel\": " << quoted(d.regionalOf.value);
        out << ",\n      \"extension\": " << quoted(calcu::settings::presetSuffix(d.model.value).substr(1))
            << ", \"pictures\": " << list(pictures) << ", \"width\": " << face.imageWidth
            << ", \"height\": " << face.imageHeight << ",\n      \"dots\": [" << dots.width << ", " << dots.height
            << "]";
        if (dots.cells) out << ", \"characters\": [" << dots.cells->columns << ", " << dots.cells->rows << "]";
        out << ", \"romVersions\": " << list(versions);
        if (sc)
        {
            std::vector<std::string> cards;   // the sizes the slots take, in KB
            for (std::size_t size : c1403::kRamCardSizes)
                if (sc->cardSlots() && c1403::ramCardFits(size, sc->cardPinOut()))
                    cards.push_back(std::to_string(size / 1024));
            out << ",\n      \"trace\": " << sc->traceModel << ", \"cpu\": " << quoted(sc->cpu)
                << ", \"banks\": " << sc->board->banks
                << ", \"firstBank\": " << static_cast<int>(sc->board->firstBank) << ", \"ownRam\": " << sc->ownRam()
                << ", \"cardSlots\": " << sc->cardSlots() << ", \"cardSizes\": [" << commaList(cards) << "]"
                << ", \"diskDrive\": " << (sc->drives ? "true" : "false")
                << ", \"asksAtColdStart\": " << (sc->coldStartAnswer ? "true" : "false");
        }
        if (sc) {   // of every version: {file: MD5}
            std::vector<std::string> roms;
            for (const VariantDescriptor& v : *sc->roms)
                for (const RomEntry& r : v.roms) {
                    const std::string entry = quoted(r.fileName) + ": " + quoted(r.md5);
                    if (std::find(roms.begin(), roms.end(), entry) == roms.end()) roms.push_back(entry);
                }
            out << ",\n      \"roms\": {" << commaList(roms) << "}";
        }
        out << " }";
        first = false;
    }
    out << "\n  ]\n}\n";
    return out.str();
}

} // namespace

// The hand-written list (EveryModel.hpp) against the catalogue: ids and
// groups in its order, and what the settings make of them.
TEST(every_model_is_the_catalogue) {
    std::vector<std::string> have, want;
    for (const MachineDescriptor& d : cu1600::familiesCatalogue(cu1600::Models::Drawn).models()) {
        const calcu::settings::KeyDecl* preset =
            cu1600::settingsDecl().find("preset", cu1600::settingsDecl().groupKey(d.model.value));
        have.push_back(d.model.value + " of " + d.group.value + ", " + calcu::settings::presetSuffix(d.model.value) + ", " +
                       (preset ? preset->firstValue : "no [preset] key"));
    }
    for (const cu1600::test::EveryModel& m : cu1600::test::kEveryModel)
        want.push_back(std::string(m.id) + " of " + m.group + ", " + m.extension + ", " +
                       (*m.startupPreset ? "examples:" : "") + m.startupPreset);
    for (const std::string& m : have)
        if (std::find(want.begin(), want.end(), m) == want.end())
            std::fprintf(stderr, "  tests/EveryModel.hpp lacks: %s\n", m.c_str());
    for (const std::string& m : want)
        if (std::find(have.begin(), have.end(), m) == have.end())
            std::fprintf(stderr, "  the catalogue lacks: %s\n", m.c_str());
    if (std::is_permutation(have.begin(), have.end(), want.begin(), want.end()) && have != want)
        std::fprintf(stderr, "  tests/EveryModel.hpp is not in the catalogue's order\n");
    CHECK(have == want);
}

TEST(models_json_matches_the_catalogue) {
    const std::string want = modelsJson();
    if (const char* write = std::getenv("CALCU1600_MODELS_JSON"); write && std::string(write) == "1")
        std::ofstream(kFile, std::ios::binary) << want;
    const bool same = calcu::testing::readText(kFile) == want;
    if (!same)
        std::printf("%s differs from the catalogue: run CalcU1600CoreTests models_json with CALCU1600_MODELS_JSON=1, "
                    "then tools/gen_models.py\n", kFile);
    CHECK(same);
}
