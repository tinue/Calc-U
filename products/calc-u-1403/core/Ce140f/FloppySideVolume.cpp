#include "Ce140f/FloppySideVolume.hpp"

#include <algorithm>
#include <array>

#include "files/HostFolder.hpp"
#include "sharpdx/sharpdx.h"

namespace c1403 {

namespace {

// libsharpdx's names are "NAME.EXT"; the volume's the 11-character form.
std::string dotted(const std::string& name) { return calcu::files::hostNameOf(name); }

std::string shortForm(const char* dottedName) {
    const std::string n(dottedName);
    const std::size_t dot = n.find('.');
    std::string out(11, ' ');
    const std::string base = n.substr(0, dot), ext = dot == std::string::npos ? "" : n.substr(dot + 1);
    for (std::size_t i = 0; i < base.size() && i < 8; ++i) out[i] = base[i];
    for (std::size_t i = 0; i < ext.size() && i < 3; ++i) out[8 + i] = ext[i];
    return out;
}

VolumeError errorOf(int rc) {
    switch (rc) {
    case SDE_OK: return VolumeError::None;
    case SDE_ERR_NOT_FOUND: return VolumeError::NotFound;
    case SDE_ERR_EXISTS: return VolumeError::Exists;
    case SDE_ERR_PROTECTED: return VolumeError::Protected;
    case SDE_ERR_DISK_FULL:
    case SDE_ERR_DIRECTORY_FULL: return VolumeError::DiskFull;
    case SDE_ERR_BAD_NAME: return VolumeError::BadName;
    case SDE_ERR_NOT_FORMATTED: return VolumeError::NotFormatted;
    default: return VolumeError::Io;
    }
}

struct Listing {
    int rc = SDE_ERR;
    std::vector<VolumeEntry> entries;
    std::uint32_t free = 0;
};

Listing listSide(const std::uint8_t* side) {
    Listing out;
    std::array<SdeDirEntry, SDE_DISK_MAX_ENTRIES> e{};
    std::size_t count = 0;
    out.rc = sde_disk_list(side, FloppyDrive::kSideSize, e.data(), e.size(), &count, &out.free);
    if (out.rc != SDE_OK) return out;
    for (std::size_t i = 0; i < count && i < e.size(); ++i)
        out.entries.push_back(VolumeEntry{shortForm(e[i].name), (e[i].attr & 0x01) != 0, e[i].size});
    return out;
}

} // namespace

VolumeError FloppySideVolume::changed(int rc) {
    if (rc == SDE_OK) ++drive_.revision;
    return errorOf(rc);
}

bool FloppySideVolume::formatted() { return present() && listSide(drive_.sideData()).rc == SDE_OK; }

std::vector<VolumeEntry> FloppySideVolume::list(const std::string& pattern) {
    std::vector<VolumeEntry> out;
    if (!present()) return out;
    for (VolumeEntry& e : listSide(drive_.sideData()).entries)
        if (calcu::files::shortNameMatches(pattern, e.name)) out.push_back(std::move(e));
    std::sort(out.begin(), out.end(), [](const VolumeEntry& a, const VolumeEntry& b) { return a.name < b.name; });
    return out;
}

std::optional<VolumeEntry> FloppySideVolume::find(const std::string& name) {
    const auto found = list(name);
    if (found.empty()) return std::nullopt;
    return found.front();
}

std::optional<std::vector<std::uint8_t>> FloppySideVolume::read(const std::string& name, VolumeError& why) {
    if (!present()) {
        why = VolumeError::Io;
        return std::nullopt;
    }
    std::uint8_t* out = nullptr;
    std::size_t len = 0;
    const int rc = sde_disk_get(drive_.sideData(), FloppyDrive::kSideSize, dotted(name).c_str(), SDE_DISK_GET_MODE_RAW,
                                SDE_LINE_ENDING_CR_LF, &out, &len, nullptr);
    if (rc != SDE_OK) {
        why = errorOf(rc);
        return std::nullopt;
    }
    std::vector<std::uint8_t> bytes(out, out + len);
    sde_buf_free(out, len);
    return bytes;
}

VolumeError FloppySideVolume::write(const std::string& name, const std::vector<std::uint8_t>& bytes) {
    if (!present()) return VolumeError::Io;
    if (name.find('?') != std::string::npos) return VolumeError::BadName;
    if (const auto e = find(name); e && e->isProtected) return VolumeError::Protected;
    // The CE-140F has no clock: no time stamp, so runs repeat byte for byte.
    return changed(sde_disk_put(drive_.sideData(), FloppyDrive::kSideSize, dotted(name).c_str(), bytes.data(),
                                bytes.size(), SDE_DISK_PUT_MODE_RAW, 0, 0, SDE_DISK_FORCE | SDE_DISK_NO_TIME, nullptr));
}

VolumeError FloppySideVolume::remove(const std::string& name) {
    if (!present()) return VolumeError::Io;
    return changed(sde_disk_delete(drive_.sideData(), FloppyDrive::kSideSize, dotted(name).c_str(), 0, nullptr));
}

VolumeError FloppySideVolume::rename(const std::string& from, const std::string& to) {
    if (!present()) return VolumeError::Io;
    return changed(sde_disk_rename(drive_.sideData(), FloppyDrive::kSideSize, dotted(from).c_str(), dotted(to).c_str()));
}

VolumeError FloppySideVolume::setProtected(const std::string& name, bool on) {
    if (!present()) return VolumeError::Io;
    return changed(sde_disk_set_attr(drive_.sideData(), FloppyDrive::kSideSize, dotted(name).c_str(), on ? 0x01 : 0x00,
                                     on ? 0x00 : 0x01, nullptr));
}

std::uint64_t FloppySideVolume::freeBytes() {
    if (!present()) return 0;
    const Listing l = listSide(drive_.sideData());
    return l.rc == SDE_OK ? l.free : 0;
}

VolumeError FloppySideVolume::format() {
    if (!present()) return VolumeError::Io;
    return changed(sde_disk_format(drive_.sideData(), FloppyDrive::kSideSize));
}

} // namespace c1403
