#pragma once
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Board1403/Board1403.hpp"
#include "Ce126p/Ce126p.hpp"
#include "Ce140f/Ce140fDrive.hpp"
#include "Ce140f/DriveLog.hpp"
#include "Ce140f/FloppySideVolume.hpp"
#include "Debug/Inspect/Inspector1403.hpp"
#include "Debug/Sc61860Debugging.hpp"
#include "Program/ProgramMemory.hpp"
#include "Machine/Sc61860Machine.hpp"
#include "media/Floppy.hpp"
#include "media/HostDriveFolder.hpp"
#include "peripherals/Controls.hpp"

// The PC-1403H and the PC-1403 behind the machine interface: board B
// with its ROMs. Reset is the RESET button with C·CE held and keeps the
// RAM; a cold boot empties it, after which the
// ROM asks MEMORY ALL CLEAR O.K.? and waits for ENTER. The POWER switch is
// the machine's own control `power` (on: ON), the keyboard's controls
// capability; reset and cold boot leave it where it is. The program
// loaders reach the RAM through c1403.program-memory. The 11-pin port takes
// one drive and the printer, each plugged in and out without a power cycle:
// the host drive (a CE-140F to the ROM, its disk a folder:
// host-drive-folder) or the CE-140F with its two disks (the media places
// floppy, X:, and floppy-y, Y:), both offering c1403.drive-log; the CE-126P
// printer (its FEED key: controls, its paper: paper-output). The INSPECTOR's
// views are the CPU's capability inspector (core/Debug/Inspect).

namespace c1403 {

class Pc1403Machine final : public Sc61860Machine {
public:
    // `ramBytes`: 0x8000 (PC-1403H) or 0x2000 (PC-1403); `traceModel`: the
    // trace header's model; `images`: the CPU ROM, then the banks 08-0B.
    Pc1403Machine(calcu::machine::MachineDescriptor, std::size_t ramBytes, std::uint16_t traceModel,
                  const std::array<const std::vector<std::uint8_t>*, 5>& images);

    void reset() override;
    void powerCycle() override { reset(); }
    void coldBoot() override;
    bool isKeyReady() const override;
    calcu::machine::DisplayOutput readDisplay() override { return board_.readDisplay(); }

    calcu::machine::Debugging* debugging() override { return &debug_; }
    calcu::machine::Plugged plugged() const override;
    std::vector<calcu::machine::CapabilityEntry> capabilities() const override;
    calcu::machine::Capability* capability(const calcu::machine::CapabilityId&) override;
    using calcu::machine::Machine::capability;

    Board1403& board() { return board_; }

    static constexpr const char* kPowerSwitch = "power";
    // The machine's own controls: the POWER switch.
    static std::vector<calcu::machine::ControlDescriptor> controls();

protected:
    // The port takes one drive: the host drive and the CE-140F both answer
    // the drive's select code.
    std::optional<std::string> productRefusal(const calcu::machine::PeripheralRequest&,
                                              const std::optional<calcu::machine::PeripheralId>& replacing) const override;
    void plug(calcu::machine::PeripheralRequest, const calcu::machine::PeripheralDescriptor&,
              calcu::machine::TickRate) override;
    void unplug(const calcu::machine::PlacePath&, const calcu::machine::PeripheralId&) override;

private:
    void powerSwitch(bool on);
    void releaseResetKey();
    int runOne() override;
    Registers registers() const override;
    void codeAt(std::uint16_t pc, std::uint8_t out[3]) const override;
    bool executes() const override { return !board_.cpu().off() && !board_.cpu().halted(); }
    void wakeIfDue() override { board_.cpu().wake(); }
    Sc61860Debugging* debugger() override { return &debug_; }
    bool boardKey(const std::string& name, bool down) override;

    // The RAM for the program loaders: the top ramBytes of the address space.
    class Memory final : public ProgramMemory {
    public:
        Memory(Board1403& b, std::size_t ramBytes) : board_(b), start_(static_cast<std::uint16_t>(0x10000 - ramBytes)) {}
        std::uint16_t ramStart() const override { return start_; }
        std::uint8_t peek(std::uint16_t a) const override { return board_.peek(a); }
        Write write(std::uint16_t a, const std::uint8_t* data, std::size_t size) override;

    private:
        Board1403& board_;
        std::uint16_t start_;
    };

    Board1403 board_;
    Sc61860Debugging debug_{board_};
    Memory memory_;
    Inspector1403 inspector_;
    calcu::peripherals::ControlTable controls_;
    calcu::machine::Ticks lastScan_ = 0;
    bool scanned_ = false;
    bool resetKeyHeld_ = false;   // C·CE, held by reset() until the ROM's next scan returns

    // The drive on the 11-pin port while it is plugged in (one at a time):
    // the host drive (its folder) or the CE-140F (its two disks); the drive
    // on the port and its log lines; their capabilities.
    struct Port11Unit {
        explicit Port11Unit(const std::string& who);
        void setFolder(const std::string& f);
        Ce140fDrive drive;
        std::vector<DriveLog::Line> lines;
        std::string folder;                    // the host drive
        std::array<FloppyDrive, 2> disks;      // the CE-140F's X: and Y:
        std::vector<std::unique_ptr<calcu::media::DiskPlace>> places;
        struct Cap {
            calcu::machine::CapabilityEntry entry;
            calcu::machine::Capability* target;
        };
        std::vector<Cap> caps;
    };
    struct FolderFace final : calcu::media::HostDriveFolder {
        Port11Unit* d = nullptr;
        std::string folder() const override { return d->folder; }
        void setFolder(const std::string& f) override { d->setFolder(f); }
    } folderFace_;
    struct LogFace final : DriveLog {
        Port11Unit* d = nullptr;
        std::vector<Line> take() override;
    } logFace_;
    std::unique_ptr<Port11Unit> unit_;
    std::optional<calcu::machine::PlugEntry> unitEntry_;
    // The printer on the port while it is plugged in.
    std::unique_ptr<Ce126p> printer_;
    std::optional<calcu::machine::PlugEntry> printerEntry_;
    calcu::media::DiskPlace::Drive diskDrive(int letter);
    Port11Plugs port11Plugs() const;
};

} // namespace c1403
