#pragma once
#include "machine/Build.hpp"
#include "machine/Catalogue.hpp"

// Calc-U-1403's catalogues and builder. Models: PC-1403H (32 KB RAM),
// PC-1403 (8 KB RAM), PC-1401 (4 KB RAM), PC-1402 (10 KB RAM); the PC-1403H
// first, the fallback. The harness's has the PC-1421 (4 KB RAM) as well,
// which has no faceplate in the GUIs yet.

namespace c1403 {

inline constexpr const char* kPc1403H = "PC-1403H";
inline constexpr const char* kPc1403 = "PC-1403";
inline constexpr const char* kPc1401 = "PC-1401";
inline constexpr const char* kPc1402 = "PC-1402";
inline constexpr const char* kPc1421 = "PC-1421";

// The 11-pin port: the connector, and the host drive on it (a CE-140F to the
// ROM, its disk a folder on the computer: Ce140f/; File ▸ Host Drive…).
// A device comes and goes without a power cycle.
inline constexpr const char* kPort11 = "11-pin";
inline constexpr const char* kPort11PinOut = "pc1403-11-pin";
// The host drive's own pin-out on the same connector: it fits its place
// only. Each place takes its own device (Takes::Chain); with the CE-140F
// in too, the folder is Y: (Pc140xMachine::assignVolumes).
inline constexpr const char* kPort11HostDrivePinOut = "pc1403-11-pin-host-drive";
// The CE-140F pocket disk drive at the place disk-drive, its drives X: and
// Y: the media places floppy and floppy-y (the Sharp pocket floppy,
// media/Floppy). With the host drive beside it, one drive answers the
// select code for both: X: the CE-140F's disk, Y: the folder.
inline constexpr const char* kCe140f = "CE-140F";
inline constexpr const char* kDiskDrivePlace = "disk-drive";
inline constexpr const char* kFloppyX = "floppy";
inline constexpr const char* kFloppyY = "floppy-y";
// Why the CE-140F's Y: takes no disk while the host drive is in beside it.
inline constexpr const char* kYIsTheHostDrive = "Y: is the host drive.";
// The CE-126P printer at the place printer, on its own pin-out of the same
// connector: the drive passes the port through, so a printer and a drive
// are on the port together (Ce126p/).
inline constexpr const char* kCe126p = "CE-126P";
inline constexpr const char* kPrinterPlace = "printer";
inline constexpr const char* kPort11PrinterPinOut = "pc1403-11-pin-printer";

// The GUIs' models; the harness's, with the PC-1421.
const calcu::machine::Catalogue& catalogue();
const calcu::machine::Catalogue& harnessCatalogue();

class Builder1403 final : public calcu::machine::MachineBuilder {
public:
    calcu::machine::BuildResult build(const calcu::machine::BuildRequest&, const calcu::machine::Catalogue&) override;
};

} // namespace c1403
