#include "media/Floppy.hpp"

#include "formats/AddressedHex.hpp"
#include "formats/Flow.hpp"
#include "formats/Yaml.hpp"
#include "media/Header.hpp"

namespace calcu::media {

namespace {

constexpr const char* kFormat = "sharp-floppy";
constexpr long kVersion = 3;
constexpr const char* kFormatV2 = "ce1600f-floppy";   // Calc-U-1600 0.9: the same body
constexpr const char* kSideKeys[2] = {"0", "1"};

HeaderRules rules(const char* format, long version) { return {format, "floppy disk", version, "disk-name", {"sides"}}; }

// The header alone (the part before `sides:`, so the image is not
// decoded); empty when it cannot be read.
Header headerOf(const std::string& text) {
    formats::YamlNode root;
    Header header;
    std::string error;
    const std::string head = text.substr(0, text.find("\nsides:"));
    if (!formats::parseYaml(head, &root, &error)) return {};
    if (!readHeader(root, rules(kFormat, kVersion), &header, &error) &&
        !readHeader(root, rules(kFormatV2, 2), &header, &error))
        return {};
    return header;
}

ReadOutcome unreadable(std::string problem) {
    ReadOutcome r;
    r.status = ReadOutcome::Status::Unreadable;
    r.problem = std::move(problem);
    if (!r.problem.empty() && r.problem.back() != '.') r.problem += '.';
    return r;
}

} // namespace

std::string formatFloppyFile(const std::string& product, const std::string& diskName,
                             const std::vector<std::uint8_t>& image, bool asTemplate, const std::string& description,
                             const std::string& saved, const std::string& insertNotice) {
    std::string out;
    out.reserve(4096);
    out += headerText({product + " floppy disk image", kFormat, kVersion, "disk-name", diskName, description,
                       insertNotice, asTemplate, saved});
    out += "sides:\n";
    for (std::size_t side = 0; side < 2; ++side) {
        const auto first = image.begin() + static_cast<std::ptrdiff_t>(side * kFloppySideSize);
        const std::vector<std::uint8_t> bytes(first, first + static_cast<std::ptrdiff_t>(kFloppySideSize));
        out += std::string("  ") + kSideKeys[side] + ":\n";
        out += "    encoding: addressed-hex\n";
        out += "    bytes: |\n";
        for (const auto& line : formats::formatAddressedHexLines(bytes)) {
            out += "      ";
            out += line;
            out += '\n';
        }
    }
    return out;
}

bool parseFloppyFile(const std::string& text, FloppyFile* out, std::string* error) {
    formats::YamlNode root;
    if (!formats::parseYaml(text, &root, error)) return false;
    Header header;
    const formats::YamlNode* format = root.find("format");
    const bool v2 = format && formats::scalarText(*format) == kFormatV2;
    if (!readHeader(root, v2 ? rules(kFormatV2, 2) : rules(kFormat, kVersion), &header, error)) return false;
    out->diskName = header.name;
    out->description = header.description;
    out->insertNotice = header.insertNotice;
    out->isTemplate = header.isTemplate;
    const formats::YamlNode* sides = root.find("sides");
    if (!sides || !sides->isMap()) {
        *error = "missing 'sides' mapping";
        return false;
    }
    if (!sides->requireOnlyKeys({"0", "1"}, error)) return false;
    out->image.clear();
    out->image.reserve(kFloppyImageSize);
    for (const char* key : kSideKeys) {
        const std::string where = std::string("side '") + key + "': ";
        const formats::YamlNode* side = sides->find(key);
        if (!side || !side->isMap()) {
            *error = where + "missing";
            return false;
        }
        if (!side->requireOnlyKeys({"encoding", "bytes"}, error)) return false;
        std::string encoding, bytesText;
        const formats::YamlNode* encNode = side->find("encoding");
        const formats::YamlNode* bytesNode = side->find("bytes");
        if (!encNode || !encNode->asString(&encoding, error) || encoding != "addressed-hex") {
            *error = where + "expected 'encoding: addressed-hex'";
            return false;
        }
        if (!bytesNode || !bytesNode->asString(&bytesText, error)) {
            *error = where + "missing 'bytes'";
            return false;
        }
        std::vector<std::uint8_t> bytes;
        if (!formats::parseAddressedHex(bytesText, static_cast<std::uint32_t>(kFloppySideSize), &bytes, error)) {
            *error = where + *error;
            return false;
        }
        out->image.insert(out->image.end(), bytes.begin(), bytes.end());
    }
    return true;
}

ReadOutcome FloppyCodec::read(const std::string& bytes, const Companion&) const {
    FloppyFile disk;
    std::string error;
    if (!parseFloppyFile(bytes, &disk, &error)) return unreadable(error);
    ReadOutcome r;
    r.status = ReadOutcome::Status::Read;
    r.info.formatVersion = static_cast<int>(kVersion);
    r.info.name = disk.diskName;
    r.info.description = disk.description;
    r.info.insertNotice = disk.insertNotice;
    r.info.isTemplate = disk.isTemplate;
    r.info.content = std::make_shared<FloppyContent>(std::move(disk.image));
    return r;
}

std::vector<FileOut> FloppyCodec::write(const Write& w, std::string& problem) const {
    const auto* disk = dynamic_cast<const FloppyContent*>(w.content.get());
    if (!disk) {
        problem = "It is not a floppy disk.";
        return {};
    }
    if (w.name.find('"') != std::string::npos || w.name.find('\n') != std::string::npos) {
        problem = "A disk name has no \" and no line end.";
        return {};
    }
    const Header kept = w.source ? headerOf(*w.source) : Header{};
    return {FileOut{"", formatFloppyFile(product_, w.name, disk->image, w.asTemplate, kept.description, w.savedAt,
                                         kept.insertNotice)}};
}

KindDecl floppyKind(const FloppyCodec& codec, std::string bundledFolder) {
    KindDecl k;
    k.id = kFloppyKind;
    k.label = "floppy disk";
    k.suffix = kFloppySuffix;
    k.bundledFolder = std::move(bundledFolder);
    k.codec = &codec;
    k.words = PresetWords{"floppy", "", "floppy", "", false};
    return k;
}

MediaPlace::Inserted DiskPlace::insert(Content c, int side) {
    const auto* disk = dynamic_cast<const FloppyContent*>(c.get());
    if (!disk) return {false, "That is not a floppy disk."};
    if (!drive_.attached()) return {false, "There is no " + driveName_ + "."};
    if (disk->image.size() != kFloppyImageSize) return {false, "The floppy disk has the wrong size."};
    if (drive_.beforeChange) drive_.beforeChange();
    if (!drive_.load(disk->image.data(), disk->image.size())) return {false, "The " + driveName_ + " did not take the disk."};
    drive_.setSide(side);
    return {};
}

Content DiskPlace::eject() {
    if (drive_.beforeChange) drive_.beforeChange();
    Content held = content();
    drive_.eject();
    return held;
}

std::optional<int> DiskPlace::side() const {
    if (!drive_.attached() || !drive_.hasDisk()) return std::nullopt;
    return drive_.side();
}

Content DiskPlace::content() const {
    if (!drive_.attached() || !drive_.hasDisk()) return nullptr;
    return std::make_shared<FloppyContent>(drive_.image());
}

} // namespace calcu::media
