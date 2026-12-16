#pragma once
#include "machine/Build.hpp"
#include "Machine/Models1403.hpp"
#include "machine/Catalogue.hpp"

// Calc-U-1403's catalogues and builder, from the models' rows (Models1403):
// the GUIs' has the models with a faceplate, the harness's every model.

namespace c1403 {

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

// What a machine of `model` is built with when nothing else is named: a
// fresh 32 KB RAM card in the PC-1360's slot 1, which has no RAM of its
// own; nothing for the other models.
std::vector<calcu::machine::PeripheralRequest> builtInPeripherals(const std::string& model);

class Builder1403 final : public calcu::machine::MachineBuilder {
public:
    calcu::machine::BuildResult build(const calcu::machine::BuildRequest&, const calcu::machine::Catalogue&) override;
};

} // namespace c1403
