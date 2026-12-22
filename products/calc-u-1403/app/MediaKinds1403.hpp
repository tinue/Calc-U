#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "machine/Catalogue.hpp"
#include "media/Header.hpp"
#include "media/Kind.hpp"

// The PC-1360's RAM cards as a kind of medium (docs/formats/media.md §5): a
// card is held by a module slot (slot-1, slot-2); its templates are the
// bundled fresh cards, one per size (frontends/qt6/resources/cards), and Name
// & Save makes an instance of one, a `.ramcard.yaml` file in the save folder.

namespace c1403 {

struct RamCardFile {
    calcu::media::Header header;
    std::vector<std::uint8_t> bytes;   // 2, 4, 8, 16 or 32 KB
};

// The file of a card. `product` names the writer in the comment line;
// the header's name is written double-quoted as it is: no '"', no line end.
std::string formatRamCardFile(const std::string& product, const RamCardFile&, const std::string& saved);
// A file of version 1; false with the reason. Without `content` the card is
// empty, all bytes 00.
bool parseRamCardFile(const std::string& text, RamCardFile* out, std::string* error);

// The kind's codec; Name & Save keeps the file's description and insert notice.
class RamCardCodec final : public calcu::media::MediumCodec {
public:
    explicit RamCardCodec(std::string product) : product_(std::move(product)) {}
    calcu::media::ReadOutcome read(const std::string& bytes, const Companion&) const override;
    std::vector<calcu::media::FileOut> write(const Write&, std::string& problem) const override;

private:
    std::string product_;
};

// The kind `ram-card`, held by a module slot; its bundled templates in
// `bundledFolder`.
calcu::media::KindDecl ramCardKind(const RamCardCodec&, std::string bundledFolder);

// The cards of the `.ramcard.yaml` files in `folder` into the catalogue, one
// peripheral per size (`RAM-8K`) with the file's name and content; a size the
// catalogue has already is passed over, as is a file that cannot be read (the
// media part's shelf logs it).
void addRamCards(calcu::machine::Catalogue&, const std::string& folder);

} // namespace c1403
