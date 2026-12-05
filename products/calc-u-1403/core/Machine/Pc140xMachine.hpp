#pragma once
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Board1403/Board1401.hpp"
#include "Board1403/Board1403.hpp"
#include "Ce126p/Ce126p.hpp"
#include "Ce140f/Ce140fDrive.hpp"
#include "Ce140f/DriveLog.hpp"
#include "Ce140f/FloppySideVolume.hpp"
#include "Debug/Inspect/Inspector1401.hpp"
#include "Debug/Inspect/Inspector1403.hpp"
#include "Debug/Sc61860Debugging.hpp"
#include "Program/ProgramMemory.hpp"
#include "Machine/Sc61860Machine.hpp"
#include "media/Cassette.hpp"
#include "media/Floppy.hpp"
#include "media/HostDriveFolder.hpp"
#include "peripherals/Controls.hpp"

// A PC-140x behind the machine interface: the PC-1403H and PC-1403 on board
// B (Board1403), the PC-1401, PC-1402 and PC-1421 on theirs (Board1401), each with its
// ROMs. Reset is the RESET button with C·CE held and keeps the RAM; a cold
// boot empties it, after which the ROM asks MEMORY ALL CLEAR O.K.? and waits
// for ENTER. The POWER switch is
// the machine's own control `power` (on: ON), the keyboard's controls
// capability; reset and cold boot leave it where it is. On board B the
// program loaders reach the RAM through c1403.program-memory. The 11-pin port takes
// two drives and the printer, each plugged in and out without a power cycle:
// the host drive (a CE-140F to the ROM, its disk a folder:
// host-drive-folder) and the CE-140F with its two disks (the media places
// floppy, X:, and floppy-y, Y:), together offering c1403.drive-log. Alone,
// the host drive's folder is X:; with the CE-140F it is Y:, beside the
// CE-140F's X: disk (its Y: disk stays in, unreached); the CE-126P
// printer (its FEED key: controls, its paper: paper-output) with its
// cassette (the media place cassette-recorder, its counter tape-deck). The INSPECTOR's
// views are the CPU's capability inspector (core/Debug/Inspect), on board B.
// The PC-1401, PC-1402 and PC-1421 have no drive places (no IO1 and IO2 on
// their port).

namespace c1403 {

class Pc140xMachine final : public Sc61860Machine {
public:
    // What the machine reads of its model's CPU ROM: the key scan routine
    // and its return (its only RTN), and the trace header's model.
    struct RomFacts {
        std::uint16_t keyScan, keyScanReturn;
        std::uint16_t traceModel;
    };
    // `board`: its ROMs loaded; `ramBytes`: 0x8000 (PC-1403H) or 0x2000 (PC-1403).
    Pc140xMachine(calcu::machine::MachineDescriptor, std::unique_ptr<Board1403> board, std::size_t ramBytes,
                  RomFacts rom);
    // `basic`: the model's BASIC; `inspector`: whether the PC-1401's INSPECTOR
    // views fit it (not the PC-1421's, whose variables sit lower).
    Pc140xMachine(calcu::machine::MachineDescriptor, std::unique_ptr<Board1401> board, const BasicDialect& basic,
                  bool inspector, RomFacts rom);

    void reset() override;
    void powerCycle() override { reset(); }
    void coldBoot() override;
    bool isKeyReady() const override;
    // A tone (BEEP, CSAVE) keeps the machine busy until it stops.
    std::vector<std::string> busyWith() const override;
    // The ROM reads the tape (Xin on, the motor running) and the cassette
    // gives nothing: none in, or it has played to its end.
    bool awaitsMedium() const override;
    std::size_t takeSound(std::span<std::int16_t> out) override { return board_->buzzer().take(out.data(), out.size()); }
    calcu::machine::DisplayOutput readDisplay() override { return board_->readDisplay(); }

    calcu::machine::Debugging* debugging() override { return &debug_; }
    calcu::machine::Plugged plugged() const override;
    std::vector<calcu::machine::CapabilityEntry> capabilities() const override;
    calcu::machine::Capability* capability(const calcu::machine::CapabilityId&) override;
    using calcu::machine::Machine::capability;

    Sc61860Board& board() { return *board_; }

    static constexpr const char* kPowerSwitch = "power";
    // The machine's own controls: the POWER switch.
    static std::vector<calcu::machine::ControlDescriptor> controls();

protected:
    void plug(calcu::machine::PeripheralRequest, const calcu::machine::PeripheralDescriptor&,
              calcu::machine::TickRate) override;
    void unplug(const calcu::machine::PlacePath&, const calcu::machine::PeripheralId&) override;

private:
    // The board, and board B's own parts: the program memory and the
    // INSPECTOR's views.
    class Memory;
    struct Owned {
        std::unique_ptr<Sc61860Board> board;
        Board1403* boardB = nullptr;
        std::size_t ramBytes = 0;
        std::unique_ptr<Memory> memory;
        Board1401* inspected1401 = nullptr;   // the board the PC-1401's INSPECTOR views read
    };
    static Owned own(std::unique_ptr<Board1403> board, std::size_t ramBytes);
    static Owned own(std::unique_ptr<Board1401> board, const BasicDialect& basic, bool inspector);
    Pc140xMachine(calcu::machine::MachineDescriptor, Owned owned, RomFacts rom);
    void powerSwitch(bool on);
    void releaseResetKey();
    int runOne() override;
    Registers registers() const override;
    void codeAt(std::uint16_t pc, std::uint8_t out[3]) const override;
    bool executes() const override { return !board_->cpu().off() && !board_->cpu().halted(); }
    void wakeIfDue() override { board_->cpu().wake(); }
    Sc61860Debugging* debugger() override { return &debug_; }
    bool boardKey(const std::string& name, bool down) override;

    // The RAM for the program loaders: [start, end) and the model's system RAM.
    class Memory final : public ProgramMemory {
    public:
        Memory(Sc61860Board& b, std::uint16_t start, std::uint32_t end, const SystemRam& sys, const BasicDialect& basic)
            : board_(b), start_(start), end_(end), sys_(sys), basic_(basic) {}
        std::uint16_t ramStart() const override { return start_; }
        std::uint32_t ramEnd() const override { return end_; }
        const SystemRam& systemRam() const override { return sys_; }
        const BasicDialect& basic() const override { return basic_; }
        std::uint8_t peek(std::uint16_t a) const override { return board_.peek(a); }
        Write write(std::uint16_t a, const std::uint8_t* data, std::size_t size) override;

    private:
        Sc61860Board& board_;
        std::uint16_t start_;
        std::uint32_t end_;
        const SystemRam& sys_;
        const BasicDialect& basic_;
    };

    std::unique_ptr<Sc61860Board> board_;
    RomFacts rom_;
    calcu::machine::Ticks scanWindow_;   // ready for this long after the last scan
    int offStep_;                        // a switched-off machine advances in steps of 2 ms
    Sc61860Debugging debug_{*board_};
    std::unique_ptr<Memory> memory_;
    std::unique_ptr<calcu::debugger::InspectorViews> inspector_;
    calcu::peripherals::ControlTable controls_;
    calcu::machine::Ticks lastScan_ = 0;
    bool scanned_ = false;
    bool resetKeyHeld_ = false;   // C·CE, held by reset() until the ROM's next scan returns

    // The drives on the 11-pin port: the CE-140F (its two disks) and the
    // host drive (its folder), each plugged in and out on its own. One
    // Ce140fDrive answers the select code while either is in; what is in
    // decides the volume behind each letter (assignVolumes).
    struct DriveUnit {
        DriveUnit();
        Ce140fDrive drive;
        std::vector<DriveLog::Line> lines;
    };
    struct Ce140fUnit {
        calcu::machine::PlugEntry entry;
        std::array<FloppyDrive, 2> disks;   // X: and Y:
        std::vector<std::unique_ptr<calcu::media::DiskPlace>> places;
    };
    struct HostUnit {
        calcu::machine::PlugEntry entry;
        std::string folder;
    };
    // What a letter holds now.
    enum class Volume { None, FloppyX, FloppyY, Folder };
    struct FolderFace final : calcu::media::HostDriveFolder {
        Pc140xMachine* m = nullptr;
        std::string folder() const override { return m->host_ ? m->host_->folder : std::string(); }
        void setFolder(const std::string& f) override { m->setFolder(f); }
    } folderFace_;
    struct LogFace final : DriveLog {
        Pc140xMachine* m = nullptr;
        std::vector<Line> take() override;
    } logFace_;
    std::unique_ptr<DriveUnit> drive_;
    std::unique_ptr<Ce140fUnit> ce140f_;
    std::unique_ptr<HostUnit> host_;
    std::array<Volume, 2> volumes_{Volume::None, Volume::None};
    void setFolder(const std::string& f);
    // The volumes behind X: and Y:: the CE-140F's disks (Y: the folder while
    // the host drive is in too), else the folder on X:.
    void assignVolumes(bool folderChanged = false);
    struct Cap {
        calcu::machine::CapabilityEntry entry;
        calcu::machine::Capability* target;
    };
    std::vector<Cap> driveCaps_;
    // The drives' capabilities, named once: "<place>/<kind>[/<media place>]".
    void rebuildCaps();
    // The printer on the port while it is plugged in, with its cassette.
    std::unique_ptr<Ce126p> printer_;
    std::unique_ptr<calcu::media::CassettePlace> cassette_;
    std::unique_ptr<calcu::peripherals::TapeDeckAccess> tape_;
    std::optional<calcu::machine::PlugEntry> printerEntry_;
    calcu::media::DiskPlace::Drive diskDrive(int letter);
    Port11Plugs port11Plugs() const;
};

} // namespace c1403
