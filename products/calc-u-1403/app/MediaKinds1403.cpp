#include "MediaKinds1403.hpp"

#include <algorithm>
#include <iterator>
#include <memory>
#include <span>

#include "Machine/RamCard.hpp"
#include "formats/AddressedHex.hpp"
#include "formats/Yaml.hpp"
#include "media/Header.hpp"

namespace c1403 {

namespace media = calcu::media;

namespace {

constexpr const char* kFormat = "ram-card";
constexpr long kVersion = 1;

media::HeaderRules rules() { return {kFormat, "RAM card", kVersion, "card-name", {"size-kb", "content"}}; }

// The header alone (the part before `content:`, so the bytes are not
// decoded); empty when it cannot be read.
media::Header headerOf(const std::string& text) {
    calcu::formats::YamlNode root;
    media::Header header;
    std::string error;
    if (!calcu::formats::parseYaml(text.substr(0, text.find("\ncontent:")), &root, &error)) return {};
    if (!media::readHeader(root, rules(), &header, &error)) return {};
    return header;
}

} // namespace

std::string formatRamCardFile(const std::string& product, const RamCardFile& card, const std::string& saved) {
    std::string out = media::headerText({product + " RAM card", kFormat, kVersion, "card-name", card.cardName,
                                         card.description, card.insertNotice, card.isTemplate, saved});
    out += "size-kb: " + std::to_string(card.bytes.size() / 1024) + "\n";
    out += "content:\n";
    out += "  encoding: addressed-hex\n";
    out += "  bytes: |\n";
    for (const auto& line : calcu::formats::formatAddressedHexLines(std::span<const std::uint8_t>(card.bytes))) {
        out += "    ";
        out += line;
        out += '\n';
    }
    return out;
}

bool parseRamCardFile(const std::string& text, RamCardFile* out, std::string* error) {
    calcu::formats::YamlNode root;
    if (!calcu::formats::parseYaml(text, &root, error)) return false;
    media::Header header;
    if (!media::readHeader(root, rules(), &header, error)) return false;
    out->cardName = header.name;
    out->description = header.description;
    out->insertNotice = header.insertNotice;
    out->isTemplate = header.isTemplate;
    out->menuSort = header.menuSort;
    long kb = 0;
    const calcu::formats::YamlNode* size = root.find("size-kb");
    if (!size || !size->asInt(&kb, error)) {
        if (!size) *error = "missing 'size-kb'";
        return false;
    }
    if (kb < 0 || !isRamCardSize(static_cast<std::size_t>(kb) * 1024)) {
        *error = "'size-kb' is " + std::to_string(kb) + ", not 2, 4, 8, 16 or 32";
        return false;
    }
    const calcu::formats::YamlNode* content = root.find("content");
    if (!content || !content->isMap()) {
        *error = "missing 'content' mapping";
        return false;
    }
    if (!content->requireOnlyKeys({"encoding", "bytes"}, error)) return false;
    std::string encoding, bytesText;
    const calcu::formats::YamlNode* encNode = content->find("encoding");
    const calcu::formats::YamlNode* bytesNode = content->find("bytes");
    if (!encNode || !encNode->asString(&encoding, error) || encoding != "addressed-hex") {
        *error = "content: expected 'encoding: addressed-hex'";
        return false;
    }
    if (!bytesNode || !bytesNode->asString(&bytesText, error)) {
        *error = "content: missing 'bytes'";
        return false;
    }
    if (!calcu::formats::parseAddressedHex(bytesText, static_cast<std::uint32_t>(kb * 1024), &out->bytes, error)) {
        *error = "content: " + *error;
        return false;
    }
    return true;
}

media::ReadOutcome RamCardCodec::read(const std::string& bytes, const Companion&) const {
    RamCardFile card;
    std::string error;
    if (!parseRamCardFile(bytes, &card, &error)) return media::ReadOutcome::unreadableFor(error);
    media::ReadOutcome r;
    r.status = media::ReadOutcome::Status::Read;
    r.info.formatVersion = static_cast<int>(kVersion);
    r.info.name = card.cardName;
    r.info.description = card.description;
    r.info.insertNotice = card.insertNotice;
    r.info.isTemplate = card.isTemplate;
    r.info.menuSort = card.menuSort;
    r.info.content = std::make_shared<RamCardContent>(std::move(card.bytes));
    return r;
}

std::vector<media::FileOut> RamCardCodec::write(const Write& w, std::string& problem) const {
    const auto* content = dynamic_cast<const RamCardContent*>(w.content.get());
    if (!content || !isRamCardSize(content->bytes.size())) {
        problem = "It is not a RAM card.";
        return {};
    }
    if (!media::writableName(w.name, "card", problem)) return {};
    const media::Header kept = w.source ? headerOf(*w.source) : media::Header{};
    RamCardFile card{w.name, kept.description, kept.insertNotice, w.asTemplate, content->bytes};
    return {media::FileOut{"", formatRamCardFile(product_, card, w.savedAt)}};
}

media::KindDecl ramCardKind(const RamCardCodec& codec) {
    media::KindDecl k;
    k.id = kRamCardKind;
    k.label = "RAM card";
    k.suffix = kRamCardSuffix;
    k.codec = &codec;
    k.heldBy = media::HeldBy::ModuleSlot;
    k.isMedium = [](const calcu::machine::PeripheralDescriptor& d) { return ramCardSizeOf(d.id.value).has_value(); };
    // The fresh cards in the size table's order, smallest first.
    k.templateSort = [](const calcu::machine::PeripheralDescriptor& d) {
        const auto size = ramCardSizeOf(d.id.value);
        const auto at = std::find(std::begin(kRamCardSizes), std::end(kRamCardSizes), size.value_or(0));
        return static_cast<int>(at - std::begin(kRamCardSizes));
    };
    // A card of its size; a new content object per request, by which the
    // media part finds the card's binding.
    k.moduleRequest = [](const media::MediumInfo& info,
                         const calcu::machine::PlacePath& place) -> std::optional<calcu::machine::PeripheralRequest> {
        const auto* content = dynamic_cast<const RamCardContent*>(info.content.get());
        if (!content || !isRamCardSize(content->bytes.size())) return std::nullopt;
        calcu::machine::PeripheralRequest r;
        r.place = place;
        r.peripheral = calcu::machine::PeripheralId{ramCardPeripheral(content->bytes.size())};
        r.content = std::make_shared<RamCardContent>(content->bytes);
        return r;
    };
    k.fitsPinOut = [](const media::MediumInfo&, const calcu::machine::PinOutId& pinOut) {
        return pinOut.value == kRamCardPinOut;
    };
    return k;
}

} // namespace c1403
