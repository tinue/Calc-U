#include "MediaKinds1403.hpp"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <system_error>
#include <utility>

#include "Machine/RamCard.hpp"
#include "files/Files.hpp"
#include "formats/AddressedHex.hpp"
#include "formats/Yaml.hpp"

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
    std::string out = media::headerText({product + " RAM card", kFormat, kVersion, "card-name", card.header.name,
                                         card.header.description, card.header.insertNotice, card.header.isTemplate, saved});
    out += "size-kb: " + std::to_string(card.bytes.size() / 1024) + "\n";
    out += "content:\n";
    return out + calcu::formats::addressedHexBlock(card.bytes, 2);
}

bool parseRamCardFile(const std::string& text, RamCardFile* out, std::string* error) {
    calcu::formats::YamlNode root;
    if (!calcu::formats::parseYaml(text, &root, error)) return false;
    if (!media::readHeader(root, rules(), &out->header, error)) return false;
    long kb = 0;
    const calcu::formats::YamlNode* size = root.find("size-kb");
    if (!size || !size->asInt(&kb, error)) {
        if (!size) *error = "missing 'size-kb'";
        return false;
    }
    if (kb < 0 || !isRamCardSize(static_cast<std::size_t>(kb) * 1024)) {
        std::string sizes;
        for (const std::size_t s : kRamCardSizes)
            sizes += (sizes.empty() ? "" : s == *std::rbegin(kRamCardSizes) ? " or " : ", ") + std::to_string(s / 1024);
        *error = "'size-kb' is " + std::to_string(kb) + ", not " + sizes;
        return false;
    }
    const calcu::formats::YamlNode* content = root.find("content");
    if (!content) {
        out->bytes.assign(static_cast<std::size_t>(kb) * 1024, 0);
        return true;
    }
    if (!content->isMap()) {
        *error = "'content' is not a mapping";
        return false;
    }
    return calcu::formats::readAddressedHexBlock(*content, static_cast<std::uint32_t>(kb * 1024), "content: ", &out->bytes,
                                                 error);
}

media::ReadOutcome RamCardCodec::read(const std::string& bytes, const Companion&) const {
    RamCardFile card;
    std::string error;
    if (!parseRamCardFile(bytes, &card, &error)) return media::ReadOutcome::unreadableFor(error);
    media::ReadOutcome r;
    r.status = media::ReadOutcome::Status::Read;
    r.info = media::infoOf(card.header);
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
    RamCardFile card{w.source ? headerOf(*w.source) : media::Header{}, content->bytes};
    card.header.name = w.name;
    card.header.isTemplate = w.asTemplate;
    return {media::FileOut{"", formatRamCardFile(product_, card, w.savedAt)}};
}

media::KindDecl ramCardKind(const RamCardCodec& codec, std::string bundledFolder) {
    media::KindDecl k;
    k.id = kRamCardKind;
    k.label = "RAM card";
    k.suffix = kRamCardSuffix;
    k.folder = calcu::settings::Folder::RamCards;
    k.bundledFolder = std::move(bundledFolder);
    k.codec = &codec;
    k.heldBy = media::HeldBy::ModuleSlot;
    k.isMedium = [](const calcu::machine::PeripheralDescriptor& d) { return ramCardSizeOf(d.id.value).has_value(); };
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
    k.fitsPinOut = [](const media::MediumInfo& info, const calcu::machine::PinOutId& pinOut) {
        const auto* content = dynamic_cast<const RamCardContent*>(info.content.get());
        return content && ramCardFits(content->bytes.size(), pinOut.value);
    };
    return k;
}

void addRamCards(calcu::machine::Catalogue& catalogue, const std::string& folder) {
    using namespace calcu::machine;
    namespace fs = std::filesystem;
    std::vector<fs::path> files;
    std::error_code ec;
    for (fs::directory_iterator it(calcu::files::toPath(folder), ec), end; !ec && it != end; it.increment(ec))
        if (calcu::files::fromPath(it->path()).ends_with(kRamCardSuffix)) files.push_back(it->path());
    std::sort(files.begin(), files.end());   // of two files of one size the first by name counts, on every system
    for (const fs::path& file : files) {
        const auto text = calcu::files::readText(file);
        RamCardFile card;
        std::string error;
        if (!text || !parseRamCardFile(*text, &card, &error)) continue;
        PeripheralDescriptor d;
        d.id = PeripheralId{ramCardPeripheral(card.bytes.size())};
        if (catalogue.peripheral(d.id)) continue;
        d.name = card.header.name;
        for (const RamCardPinOut& p : kRamCardPinOuts)
            if (RamCards::fits(p.layout, card.bytes.size())) d.fits.push_back(PinOutId{p.id});
        d.components = {ComponentDescriptor{ComponentId{"ram"}, d.name, Depth::Functional, std::nullopt}};
        d.productData = std::make_shared<RamCardContent>(std::move(card.bytes));
        catalogue.addPeripheral(std::move(d));
    }
}

} // namespace c1403
