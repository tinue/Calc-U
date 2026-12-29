#pragma once
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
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

// `mount-host-drive {dir}` (an operation for a plug): chooses the folder.
// Everything plugged in that works with one gets it as a media swap (the
// machine goes on). Where nothing does, and always where the model has the
// place kHostDrivePlace, the host drive is plugged in with it, but never in
// the place of another module: then the folder is only kept, with a notice.
// The chosen folder also goes to what is plugged in later (HostDrivePart).
// An empty `dir` unplugs the drive from the place kHostDrivePlace; a module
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

// The product's folders for the host drive.
struct HostDriveFolders {
    // Models with the same key share the chosen folder; null: all do.
    std::function<std::string(const machine::ModelId&)> kind;
    // The folder for what is plugged in when none was chosen in this session
    // (the settings'); null: none (the harness, whose runs depend on nobody's
    // settings).
    std::function<std::string(const machine::ModelId&)> remembered;
};

// The command, and the folder of a peripheral that works with one
// (takesHostFolder) however it is plugged in: the request's own (a preset's
// host-drive:), else that of the machine's host drive, else the one chosen in
// this session, else the remembered one. The folder, or that there is none,
// goes along when the machine is built again in another variant.
class HostDrivePart final : public sessions::SessionPart {
public:
    HostDrivePart(startup::MachineControl& control, bool hostFolders, HostDriveFolders folders)
        : control_(control), hostFolders_(hostFolders), folders_(std::move(folders)) {}
    void attach(sessions::SessionSetup&) override;

private:
    void complete(std::vector<machine::PeripheralRequest>&, const machine::ModelId&, machine::Machine* running);
    std::string folderFor(const machine::ModelId&, machine::Machine* running);
    std::string kindOf(const machine::ModelId& m) const { return folders_.kind ? folders_.kind(m) : std::string(); }

    startup::MachineControl& control_;
    bool hostFolders_;
    HostDriveFolders folders_;
    std::map<std::string, std::string> chosen_;   // by kind
    sessions::SessionContext* context_ = nullptr;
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
