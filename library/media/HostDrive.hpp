#pragma once
#include <optional>
#include <string>
#include <vector>

#include "control/ControlRules.hpp"
#include "machine/Catalogue.hpp"
#include "media/HostDriveFolder.hpp"
#include "presets/Vocabulary.hpp"
#include "sessions/Messages.hpp"
#include "sessions/SessionPart.hpp"
#include "shell/ShellProduct.hpp"
#include "startup/MachineControl.hpp"

// The host drive of every product that has one (media/HostDriveFolder):
// File ▸ Host Drive… and Unmount, the command behind them, the two control
// entries that enable them, and the preset key `host-drive: { folder: … }`.
// The library parts add them when the product's catalogue has the
// peripheral kHostDrive (parts/LibraryParts). Whether the host hands the
// session a folder is said once, in the session's setup
// (LibraryPartsSetup::hostFolders): a host that cannot (the Web) gets no
// entries, so the items are not there, and the command and the preset key
// are refused.

namespace calcu::media {

// `mount-host-drive {dir}` (an operation for a plug): the host drive with
// the folder `dir`, plugged in when it is not (with what the machine's
// pin-out has follow an attach); when it is, a media swap (the machine goes
// on). An empty `dir` unplugs it from the place kHostDrivePlace; a module
// (drivePlace) only loses the folder, since it may hold a program.
inline const sessions::CommandName kMountHostDriveCommand{"mount-host-drive"};

// The control state's entries: {available, reason} for Host Drive…, and
// {folder ("" none), available, reason, label} for Unmount ("Unmount "<the
// folder's name>"" while one is mounted).
inline constexpr const char* kHostDriveEntry = "host-drive";
inline constexpr const char* kHostDriveFolderEntry = "host-drive-folder";

// The menu items (File, with the media).
inline constexpr const char* kItemHostDrive = "host-drive";
inline constexpr const char* kItemUnmountHostDrive = "unmount-host-drive";

inline constexpr const char* kNoHostFolderHere = "A host folder cannot be mounted here.";
inline constexpr const char* kNoFolderMounted = "No folder is mounted.";

// Whether a model of the catalogue has the host drive.
bool hasHostDrive(const machine::Catalogue&);
// Where the model has its host drive: the place kHostDrivePlace, else a place
// that a peripheral working with a folder fits (takesHostFolder: a module of
// the PC-1500). None: the model has none.
struct DrivePlace {
    machine::PlacePath place;
    machine::PeripheralId peripheral;
};
std::optional<DrivePlace> drivePlace(const machine::Catalogue&, const machine::MachineDescriptor&);

// The product's control rules with the host drive's entries in front of its
// own, and the place unavailable where no folder can be mounted.
class HostDriveRules final : public control::ControlRules {
public:
    HostDriveRules(const control::ControlRules* product, const machine::Catalogue& catalogue, bool hostFolders)
        : product_(product), catalogue_(catalogue), hostFolders_(hostFolders) {}
    std::optional<std::string> unavailable(const control::EntryKey&, const machine::Machine&) const override;
    void productEntries(const machine::Machine&, const control::ControlState&,
                        std::vector<control::ProductEntry>&) const override;

private:
    const control::ControlRules* product_;
    const machine::Catalogue& catalogue_;
    bool hostFolders_;
};

// The command; the folder goes along when the machine is built again in
// another variant.
class HostDrivePart final : public sessions::SessionPart {
public:
    HostDrivePart(startup::MachineControl& control, bool hostFolders) : control_(control), hostFolders_(hostFolders) {}
    void attach(sessions::SessionSetup&) override;

private:
    startup::MachineControl& control_;
    bool hostFolders_;
};

// The preset key `host-drive: { folder: <path> }` (a path relative to the
// preset's folder).
void addHostDriveKey(presets::Vocabulary&, bool hostFolders);

// File ▸ Host Drive… (the host binds its folder chooser, which then sends
// kMountHostDriveCommand) and Unmount, after the product's media items,
// each there while the control state lists its entry; the place gets no
// control of its own.
void addHostDriveItems(shell::ShellProduct&);

} // namespace calcu::media
