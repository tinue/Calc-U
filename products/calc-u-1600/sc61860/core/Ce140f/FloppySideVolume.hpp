#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "Port11/WholeFileVolume.hpp"
#include "media/Floppy.hpp"

// One CE-140F drive with the disk in it: the Sharp pocket floppy (media/Floppy,
// two 64 KB sides, turned by hand), whose filesystem is the CE-1600F's (the
// PC-1600's F2H layout: 62 464 bytes and 48 files per side, the CE-140F
// manual's figures; libsharpdx reads and writes it). The disk's bytes are the
// drive's; the volume works on the side up, and every change bumps the
// revision, so the media part saves the disk.

namespace c1403 {

struct FloppyDrive {
    static constexpr std::size_t kSideSize = calcu::media::kFloppySideSize;
    std::vector<std::uint8_t> image;   // both sides, side 0 first; empty: no disk
    int side = 0;
    std::uint64_t revision = 0;
    bool hasDisk() const { return image.size() == calcu::media::kFloppyImageSize; }
    std::uint8_t* sideData() { return image.data() + static_cast<std::size_t>(side) * kSideSize; }
};

class FloppySideVolume final : public WholeFileVolume {
public:
    FloppySideVolume(FloppyDrive& drive, std::string where) : drive_(drive), where_(std::move(where)) {}

    bool present() const override { return drive_.hasDisk(); }
    std::vector<VolumeEntry> list(const std::string& pattern, VolumeError& why) override;
    std::optional<std::vector<std::uint8_t>> read(const std::string& name, VolumeError& why) override;
    VolumeError write(const std::string& name, const std::vector<std::uint8_t>& bytes) override;
    VolumeError remove(const std::string& name) override;
    VolumeError rename(const std::string& from, const std::string& to) override;
    VolumeError setProtected(const std::string& name, bool on) override;
    std::uint64_t freeBytes() override;
    VolumeError format() override;
    std::string where() const override { return where_; }

    // Whether libsharpdx can list the side (formatted, not corrupt).
    bool formatted() override;

private:
    VolumeError changed(int rc);
    FloppyDrive& drive_;
    std::string where_;
};

} // namespace c1403
