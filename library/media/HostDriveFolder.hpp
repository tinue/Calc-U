#pragma once
#include <string>
#include <utility>

#include "machine/Capability.hpp"
#include "machine/ProductData.hpp"

// The host drive: a folder on the computer as a disk drive of the machine
// (Calc-U-1600's: S3: on the PC-1600, X: on the SC61860 models). A product that has one puts the
// peripheral kHostDrive at a place kHostDrivePlace of its own (no control on
// the bar: File ▸ Host Drive… gives the folder) and gives the capability
// HostDriveFolder; media/HostDrive does the rest (the command, the menu
// entries, the preset key). Only the machine's own drive code is the
// product's. This header names only the machine's side, so a product's core
// can include it.

namespace calcu::media {

inline constexpr const char* kHostDrive = "host-drive";        // the peripheral
inline constexpr const char* kHostDrivePlace = "host-drive";   // its place

// The folder of a plugged host drive (UTF-8). setFolder is a media swap: the
// machine goes on, the drive now works in the other folder.
class HostDriveFolder : public machine::Capability {
public:
    static constexpr machine::KindId kKind{"host-drive-folder"};
    machine::KindId kind() const override { return kKind; }

    virtual std::string folder() const = 0;
    virtual void setFolder(const std::string& folder) = 0;
};

// The content of a request for the host drive: its folder (UTF-8).
class HostDriveRequest final : public machine::ProductData {
public:
    explicit HostDriveRequest(std::string f) : folder(std::move(f)) {}
    std::string folder;
};

} // namespace calcu::media
