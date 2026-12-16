#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "machine/ProductData.hpp"
#include "media/Kind.hpp"
#include "media/MediaPlace.hpp"

// The Sharp 2.5" pocket floppy disk (docs/formats/media.md §2): two sides of
// 64 KB, turned by hand, each its own volume with Sharp's FAT. The PC-1600's
// CE-1600F and the PC-1403's CE-140F take the same disk, so one file serves
// both products: `sharp-floppy`, version 3 (the `ce1600f-floppy` version 2
// of Calc-U-1600 0.9 is still read). The file knows nothing about files: the
// filesystem is the machine's (the CE-1600P ROM) or libsharpdx's (the
// CE-140F).

namespace calcu::media {

inline constexpr std::size_t kFloppySideSize = 0x10000;   // 16 tracks × 8 sectors × 512 bytes
inline constexpr std::size_t kFloppyImageSize = 2 * kFloppySideSize;
inline constexpr const char* kFloppyKind = "floppy-disk";
inline constexpr const char* kFloppySuffix = ".floppy.yaml";

// A disk: both sides, side 0 first.
class FloppyContent final : public machine::ProductData {
public:
    explicit FloppyContent(std::vector<std::uint8_t> i) : image(std::move(i)) {}
    std::vector<std::uint8_t> image;
};

struct FloppyFile {
    std::string diskName, description, insertNotice;
    bool isTemplate = false;
    int menuSort = 0;                  // `menu-sort`, read only
    std::vector<std::uint8_t> image;   // kFloppyImageSize bytes
};

// The file of a disk, version 3. `product` names the writer in the comment
// line ("Calc-U-1403"). `diskName` is written double-quoted as it is: no '"',
// no line end.
std::string formatFloppyFile(const std::string& product, const std::string& diskName,
                             const std::vector<std::uint8_t>& image, bool asTemplate, const std::string& description,
                             const std::string& saved, const std::string& insertNotice = {});
// A file of version 3, or of version 2; false with the reason.
bool parseFloppyFile(const std::string& text, FloppyFile* out, std::string* error);

// The kind's codec: reads both versions, writes version 3 with the product's
// comment line; Name & Save keeps the file's description and insert notice.
class FloppyCodec final : public MediumCodec {
public:
    explicit FloppyCodec(std::string product) : product_(std::move(product)) {}
    ReadOutcome read(const std::string& bytes, const Companion&) const override;
    std::vector<FileOut> write(const Write&, std::string& problem) const override;

private:
    std::string product_;
};

// The kind `floppy-disk` (the preset words `floppy`), its bundled templates
// in `bundledFolder`.
KindDecl floppyKind(const FloppyCodec&, std::string bundledFolder);

// The library's bundled disks (Blank, Formatted) lie in `floppies/` of an
// app's or a Web page's bundled data, whichever product carries them; the
// source tree's folder, for the harness and the tests, is
// media/SourceTreeMedia.hpp.
inline constexpr const char* kBundledFloppiesFolder = "floppies";
std::string bundledFloppies(const std::string& dataFolder);

// A drive's place for the disk, over the drive's own calls (a holding place
// with sides 0 and 1). `driveName` words the refusals ("There is no
// CE-1600F.").
class DiskPlace final : public MediaPlace {
public:
    struct Drive {
        std::function<bool()> attached, hasDisk, active;   // active: MediaPlace::active (none: never)
        std::function<std::uint64_t()> activity = {};         // MediaPlace::activity (none: 0)
        std::function<bool(const std::uint8_t*, std::size_t)> load;
        std::function<void()> eject;
        std::function<std::vector<std::uint8_t>()> image;
        std::function<std::uint64_t()> revision;
        std::function<int()> side;
        std::function<void(int)> setSide;
        // Before a disk goes in or out: what the drive still has to write
        // goes onto the disk in (its open files); none: nothing.
        std::function<void()> beforeChange = {};
        // Why the user puts no disk in now, though the drive is there (one
        // put back after a variant switch still goes in); none: it takes one.
        std::function<std::optional<std::string>()> refusesDisk = {};
    };
    DiskPlace(machine::MediaPlaceId id, std::string driveName, Drive d)
        : id_(std::move(id)), driveName_(std::move(driveName)), drive_(std::move(d)) {}
    machine::MediaPlaceId id() const override { return id_; }
    Inserted insert(Content, int side) override;
    std::optional<std::string> refusesMedium() const override {
        return drive_.refusesDisk ? drive_.refusesDisk() : std::nullopt;
    }
    Content eject() override;
    std::optional<int> side() const override;
    Content content() const override;
    std::uint64_t revision() const override { return drive_.revision(); }
    bool waitsForMedium() const override { return false; }
    bool active() const override { return drive_.active && drive_.active(); }
    std::uint64_t activity() const override { return drive_.activity ? drive_.activity() : 0; }

private:
    machine::MediaPlaceId id_;
    std::string driveName_;
    Drive drive_;
};

} // namespace calcu::media
