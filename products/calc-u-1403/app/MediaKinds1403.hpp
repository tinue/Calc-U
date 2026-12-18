#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "media/Header.hpp"
#include "media/Kind.hpp"

// The PC-1360's RAM cards as a kind of medium (docs/formats/media.md §5): a
// card is held by a module slot (slot-1, slot-2); its templates are the
// fresh cards of the catalogue, one per size (Machine/RamCard), and Name &
// Save makes an instance of one, a `.ramcard.yaml` file in the save folder.

namespace c1403 {

struct RamCardFile {
    calcu::media::Header header;
    std::vector<std::uint8_t> bytes;   // 2, 4, 8, 16 or 32 KB
};

// The file of a card. `product` names the writer in the comment line;
// the header's name is written double-quoted as it is: no '"', no line end.
std::string formatRamCardFile(const std::string& product, const RamCardFile&, const std::string& saved);
// A file of version 1; false with the reason.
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

// The kind `ram-card`, held by a module slot.
calcu::media::KindDecl ramCardKind(const RamCardCodec&);
// The fresh cards in the size table's order, smallest first.
calcu::media::ModuleListing moduleListing();

} // namespace c1403
