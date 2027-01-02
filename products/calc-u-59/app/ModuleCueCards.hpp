#pragma once
#include "CueCard.hpp"
#include "roms/RomSet.hpp"
#include <functional>
#include <map>
#include <string>
#include <string_view>

// The module cue cards of a Solid State ROM module
// (docs/formats/modules.md §2.3): the `cue-cards:` items of the
// module's `<ID>.rom.yaml` in the ROM set, each a cue card block plus
// `program` (1–99) and `id`, drawn as a module card (CueCardTemplate::
// SolidState). A file that cannot be read, or an item that breaks the block,
// gives none of its cards and the problem through `problem`. A program that is
// not the user's (TIModuleInfo::userPrograms) has a card that says so, in place
// of the file's.

namespace cu59 {

std::map<int, CueCardContent> moduleCueCards(const calcu::roms::RomSet&, std::string_view moduleID,
                                             const std::function<void(const std::string&)>& problem = {});
/// The same from a module file's text (`file` names it in a problem).
std::map<int, CueCardContent> moduleCueCardsOf(std::string_view text, const std::string& file,
                                               const std::function<void(const std::string&)>& problem = {});

/// The menu labels of a module's programs by number: "02  TITLE" with the title
/// as the card prints it, "Pgm 02" where the card names only the module. Only the
/// user's programs.
std::map<int, std::string> programLabels(const std::map<int, CueCardContent>& cards, std::string_view moduleID);

} // namespace cu59
