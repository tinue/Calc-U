#include "ModuleCueCards.hpp"
#include "CueCardMarkup.hpp"
#include "CueCardYaml.hpp"
#include "../core/TICatalogue.hpp"
#include "formats/Flow.hpp"
#include "formats/Yaml.hpp"
#include <cstdio>

namespace cu59 {

using calcu::formats::YamlNode;

namespace {

const TIModuleInfo* infoOf(std::string_view moduleID) {
    for (const auto& m : tiModules())
        if (m.id == moduleID) return &m;
    return nullptr;
}

CueCardContent internalCard(const TIModuleInfo& m) {
    CueCardContent c;
    c.template_ = CueCardTemplate::SolidState;
    c.title = m.name;
    c.id = m.id;
    c.row1 = "INTERNAL MODULE USE";
    c.row2 = "NOT FOR END USERS";
    c.row2Align = TextAlign::Center;
    return c;
}

} // namespace

std::map<int, CueCardContent> moduleCueCards(const calcu::roms::RomSet& roms, std::string_view moduleID,
                                             const std::function<void(const std::string&)>& problem) {
    if (moduleID.empty()) return {};
    const std::string file = std::string(moduleID) + ".rom.yaml";
    const auto* bytes = roms.bytes(file);
    if (!bytes) {
        if (problem) problem("The cue cards of " + file + " cannot be read: the file is not in the ROM set.");
        return {};
    }
    auto cards = moduleCueCardsOf(std::string_view(reinterpret_cast<const char*>(bytes->data()), bytes->size()), file, problem);
    if (const auto* m = infoOf(moduleID))
        for (auto& [program, card] : cards)
            if (program > m->userPrograms) card = internalCard(*m);
    return cards;
}

std::map<int, CueCardContent> moduleCueCardsOf(std::string_view text, const std::string& file,
                                               const std::function<void(const std::string&)>& problem) {
    std::map<int, CueCardContent> out;
    auto fail = [&](const std::string& why) {
        if (problem) problem("The cue cards of " + file + " cannot be read: " + why);
        return std::map<int, CueCardContent>{};
    };
    YamlNode root;
    std::string error;
    if (!calcu::formats::parseYaml(std::string(text), &root, &error)) return fail(error);
    const YamlNode* cards = root.find("cue-cards");
    if (!cards) return out;
    if (!cards->isSeq()) return fail("cue-cards: is a list.");
    for (const YamlNode& item : cards->seq) {
        if (!item.isMap()) return fail("line " + std::to_string(item.line) + ": a cue card is a block.");
        const YamlNode* program = item.find("program");
        int n = 0;
        try {
            n = program ? std::stoi(calcu::formats::scalarText(*program)) : 0;
        } catch (...) {
            n = 0;
        }
        if (n < 1 || n > 99) return fail("line " + std::to_string(item.line) + ": program: is 1 to 99.");
        YamlNode block = item;   // the cue card block without the module's keys
        std::string id;
        block.map.clear();
        for (const auto& [k, v] : item.map) {
            if (k == "program") continue;
            if (k == "id") {
                id = calcu::formats::scalarText(v);
                continue;
            }
            block.map.emplace_back(k, v);
        }
        std::string why;
        auto card = readStandAloneCueCard(block, [&](int line, const std::string& m) {
            if (why.empty()) why = "line " + std::to_string(line) + ": " + m;
        });
        if (!card) return fail(why);
        card->template_ = CueCardTemplate::SolidState;
        card->id = id;
        if (!out.emplace(n, *card).second) return fail("program " + std::to_string(n) + " has two cue cards.");
    }
    return out;
}

std::map<int, std::string> programLabels(const std::map<int, CueCardContent>& cards, std::string_view moduleID) {
    const auto* info = infoOf(moduleID);
    const std::string module = info ? info->name : "";
    std::map<int, std::string> out;
    for (const auto& [program, card] : cards) {
        if (info && program > info->userPrograms) continue;
        char number[8];
        std::snprintf(number, sizeof number, "%02d", program);
        const std::string title = cueCardPlainText(card.title);
        out[program] = title.empty() || title == module ? std::string("Pgm ") + number : std::string(number) + "  " + title;
    }
    return out;
}

} // namespace cu59
