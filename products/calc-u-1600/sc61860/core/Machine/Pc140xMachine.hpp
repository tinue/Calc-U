#pragma once
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Board/RamCardSlots.hpp"
#include "Ce126p/Ce126p.hpp"
#include "Port11/Ce140fDrive.hpp"
#include "Ce140f/DriveLog.hpp"
#include "Ce140f/FloppySideVolume.hpp"
#include "Debug/Inspect/Port11Plugs.hpp"
#include "Debug/Sc61860Debugging.hpp"
#include "debugger/Inspector.hpp"
#include "Program/ProgramMemory.hpp"
#include "Machine/Models1403.hpp"
#include "Machine/Sc61860Machine.hpp"
#include "media/Cassette.hpp"
#include "media/Floppy.hpp"
#include "media/HostDriveFolder.hpp"
#include "media/MediaPlace.hpp"
#include "peripherals/Controls.hpp"

// A PC-140x behind the machine interface, built from its model's row
// (Models1403): the PC-1403H, PC-1403 and PC-1460 on board B (Board1403), the
// PC-1401, PC-1402 and PC-1421 on theirs (Board1401), the PC-1360 (Board1360)
// and the PC-1261 (Board1261) on their own, each with its ROMs.
// Reset is the RESET button with C·CE held and keeps the RAM; a cold boot
// empties it, after which the PC-1403's ROM asks MEMORY ALL CLEAR O.K.? and
// waits for ENTER. The POWER switch is the machine's own control `power`
// (on: ON), the keyboard's controls capability; reset and cold boot leave it
// where it is. The program loaders reach the RAM through
// c1403.program-memory; the INSPECTOR's views are the CPU's capability
// inspector (core/Debug/Inspect) where the row has them. The 11-pin port
// takes two drives and the printer, each plugged in and out without a power
// cycle: the host drive (a CE-140F to the ROM, its disk a folder:
// host-drive-folder) and the CE-140F with its two disks (the media places
// floppy, X:, and floppy-y, Y:), together offering c1403.drive-log. Alone,
// the host drive's folder is X:; with the CE-140F it is Y:, beside the
// CE-140F's X: disk (its Y: disk stays in, unreached); the CE-126P printer
// (its FEED key: controls, its paper: paper-output) with its cassette (the
// media place cassette-recorder, its counter tape-deck). A model without
// drives (Model1403) has no drive places. RAM cards go into the slots, the
// PC-1360's slot-1 and slot-2, the PC-1460's and PC-1350's slot-1 (Machine/RamCard), each
// card the module medium of its slot (`<slot>/module-medium`).

namespace c1403 {

class Pc140xMachine final : public Sc61860Machine {
public:
    // `board`: the model's (buildBoard), its ROMs loaded.
    Pc140xMachine(calcu::machine::MachineDescriptor, std::optional<calcu::machine::VariantId> variant,
                  std::unique_ptr<Sc61860Board> board, const Model1403& model);

    void reset() override;
    // With card slots switchedOn(); the others' a reset.
    void powerCycle() override;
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
    // The slide switch of a model that has one for the power and the mode: the
    // same slide as `power` and the keys of its positions.
    static constexpr const char* kSlideSwitch = "slide";
    // The model's own controls: the POWER switch, and the slide switch with its
    // positions from OFF up.
    static std::vector<calcu::machine::ControlDescriptor> controls(const Sc61860Keyboard::Matrix&);

protected:
    void plug(calcu::machine::PeripheralRequest, const calcu::machine::PeripheralDescriptor&,
              calcu::machine::TickRate) override;
    void unplug(const calcu::machine::PlacePath&, const calcu::machine::PeripheralId&) override;

private:
    void powerSwitch(bool on);
    void slideTo(const std::string& position);
    void slideMoved();   // the slide's control follows the keyboard
    // The ROM's key wait has taken the slide's position as its mode.
    bool slideTaken() const;
    void releaseResetKey();
    // A machine with card slots switched off with its POWER switch and on
    // again: the mark its OFF routine leaves in (20-27), Model1403::powerOffMark
    // [ROM:pc1360/B3-1360.rom@5940] [ROM:pc1460/introm.bin@04D6]
    // [ROM:pc1350/cpu-1350.rom@04BF], then the
    // power-on code, which checks the cards as they are now: a formatted one
    // is kept, before a fresh one is cleared it asks
    // [ROM:pc1360/B3-1360.rom@41F1] [ROM:pc1460/extrom02.bin@417C]. Its first start, the start after a card
    // change and a power cycle; a card goes in with the power off.
    void switchedOn();
    int runOne() override;
    Registers registers() const override;
    void codeAt(std::uint16_t pc, std::uint8_t out[3]) const override;
    bool executes() const override { return !board_->cpu().off() && !board_->cpu().halted(); }
    void wakeIfDue() override { board_->cpu().wake(); }
    Sc61860Debugging* debugger() override { return &debug_; }
    bool boardKey(const std::string& name, bool down) override;

    // The RAM for the program loaders, as the model's row gives it; with
    // card slots from the lowest address of the cards as the CPU reaches them
    // now (FFFF with no card, the PC-1350's own RAM) to the row's end.
    class Memory final : public ProgramMemory {
    public:
        // `cards`: the board's card slots, nullptr for a board without.
        Memory(Sc61860Board& b, const Model1403& m, const RamCardSlots* cards) : board_(b), model_(m), cards_(cards) {}
        std::uint16_t ramStart() const override;
        std::uint32_t ramEnd() const override { return model_.ramEnd; }
        const SystemRam& systemRam() const override { return *model_.systemRam; }
        const BasicDialect& basic() const override { return *model_.basic; }
        std::uint8_t peek(std::uint16_t a) const override { return board_.peek(a); }
        Write write(std::uint16_t a, const std::uint8_t* data, std::size_t size) override;

    private:
        Sc61860Board& board_;
        const Model1403& model_;
        const RamCardSlots* cards_;
    };

    std::unique_ptr<Sc61860Board> board_;
    const Model1403& model_;
    RamCardSlots* cards_;                // board_'s card slots, nullptr without
    calcu::machine::Ticks scanWindow_;   // ready for this long after the last scan
    int offStep_;                        // a switched-off machine advances in steps of 2 ms
    Sc61860Debugging debug_{*board_, model_.passThrough};
    Memory memory_{*board_, model_, cards_};
    std::unique_ptr<calcu::debugger::InspectorViews> inspector_;
    calcu::peripherals::ControlTable controls_;
    calcu::machine::Ticks lastScan_ = 0;
    std::string slideAt_;                // the slide's position as last moved
    bool slidePending_ = false;          // the ROM has not scanned the keys at it yet
    bool scanned_ = false;
    bool resetKeyHeld_ = false;   // C·CE, held by reset() until the ROM's next scan returns

    // The drives on the 11-pin port: the CE-140F (its two disks) and the
    // host drive (its folder), each plugged in and out on its own. One
    // Ce140fDrive answers the select code while either is in; what is in
    // decides the volume behind each letter (assignVolumes).
    struct DriveUnit {
        DriveUnit();
        Ce140fDrive drive;
        Ce140fWire wire{drive};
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
    // Two drives while Y: has a disk of its own, else one.
    void countDrives();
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

    // The module slots: the RAM card in each, the module medium of its
    // slot. Its content is the card as switching off leaves it
    // (RamCardSlots::cardSwitchedOff), made again when the card changes.
    struct CardSlot final : calcu::media::ModuleMedium {
        const Sc61860Board* board = nullptr;
        RamCardSlots* cards = nullptr;
        int slot = 0;
        std::optional<calcu::machine::PlugEntry> entry;
        calcu::machine::CapabilityId capabilityId() const;   // of the card in it
        calcu::media::Content content() const override;
        std::uint64_t revision() const override { return cards->cardRevision(slot); }

    private:
        mutable calcu::media::Content copy_;
        mutable std::uint64_t copied_ = 0;
        mutable bool copiedOff_ = false;
    };
    std::array<CardSlot, 2> cardSlots_;
    // The slot (0, 1) of a card place of the model, none for another place.
    std::optional<int> cardSlotAt(const calcu::machine::PlacePath&) const;
};

} // namespace c1403
