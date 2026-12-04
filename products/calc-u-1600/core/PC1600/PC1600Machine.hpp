#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "../Connector/BusRomCard.hpp"
#include "../Connector/CE1600FCard.hpp"
#include "../Connector/CE1600PCard.hpp"
#include "../Connector/PC1600HostDriveCard.hpp"
#include "../Connector/Ce150Card.hpp"
#include "../Connector/Ce158Port.hpp"
#include "../Connector/ExpansionCard.hpp"
#include "../CPU/LH5803/LH5803.hpp"
#include "../CPU/LH5803/LH5803SharedMemory.hpp"
#include "../CPU/DebugStop.hpp"
#include "../CPU/SC7852/SC7852.hpp"
#include "../Machine/SharpMachine.hpp"
#include "../Machine/StateRecords.hpp"
#include "../PC1500/PC1500TraceFile.hpp"
#include "../Serial/SerialPortCapability.hpp"
#include "peripherals/TapeDeck.hpp"
#include "PC1600Bank.hpp"
#include "PC1600BusArbiter.hpp"
#include "PC1600Clocks.hpp"
#include "PC1600Memory.hpp"

/// A value-type snapshot of PC1600Display's pixel state -- unlike
/// PC1500Display (itself a snapshot built from RAM bytes), PC1600Display is
/// a live, continuously-written HD61102 controller pair, so a reader gets a
/// copy of one moment. Row-major ([row][col]).
struct PC1600DisplaySnapshot {
    bool pixels[PC1600Display::kHeight][PC1600Display::kWidth]{};
    bool clockEnabled{false};
    bool ic2On{false}, ic3On{false};   // each controller's own display on/off
    StatusLine statusLine;
};

// A PC-1600: the core and the calcu::machine::Machine in one class. Ticks
// are SC7852 T-states at 3,580,000 per second; the LH5803 and everything
// else are counted in them. An advance runs whole steps of whichever CPU
// has the bus, and steps of 256 while the machine is switched off.
//
// Owns both CPUs, the bus arbiter, and the bank/memory decoders -- does
// NOT reuse PC1500Machine: the PC-1600 is architecturally a dual-CPU,
// bank-switched machine with no PC-1500/1500A analog, and forcing a
// shared facade would drag that complexity into the simpler PC-1500A
// build.
//
// step() dispatches to whichever CPU PC1600BusArbiter says currently owns
// the bus; only one CPU ever executes per step() call, matching the real
// hardware's ELH#-gated single-owner bus. reset() always starts on SC7852
// (architecturally guaranteed, not configurable -- see
// Ref/Machines/PC-1600-Machine-Overview.md §6).
//
// Threading: single-threaded, no lock. Above the core it is reached only as
// a calcu::machine::Machine (built by SharpMachineBuilder; the CTest
// CalcU1600CoreSeam keeps its name out of app/ and the frontends).
class PC1600Machine final : public sharp::SharpMachine {
public:
    PC1600Machine(const calcu::machine::MachineDescriptor&, const calcu::machine::VariantId&);
    // The PC-1600's descriptor of sharpCatalogue(), its default ROM variant.
    PC1600Machine();
    ~PC1600Machine() override;

    calcu::machine::Ticks tickCount() const override { return m_elapsedTStates; }
    calcu::machine::DisplayOutput readDisplay() override;
    calcu::machine::Capability* capability(const calcu::machine::CapabilityId&) override;
    using SharpMachine::capability;
    std::size_t takeSound(std::span<std::int16_t> out) override { return drainAudio(out.data(), out.size()); }

    /// Seed the sub-CPU's real-time clock. Values are plain decimal
    /// (year = full 4-digit); they are packed to the LU-57813P's BCD
    /// fields here, and the one-shot cold-start guard is armed so the very
    /// next boot's calendar init doesn't wipe the seed. The GUI/CLI calls
    /// this at startup (and after ALL RESET) from the host clock;
    /// thereafter the clock free-runs off emulated cycles (the 1 Hz
    /// accumulator in step()) and is never re-synced -- the same
    /// crystal-driven behavior the real chip has. `millisecond` (0-999)
    /// is the host's sub-second phase: the chip only takes whole seconds,
    /// so it preloads the 1 Hz accumulator instead, and the emulated
    /// second rolls over in step with the host's (dropping it left the
    /// clock up to ~1 s behind).
    void seedClock(int year, int month, int day, int hour, int minute, int second, int millisecond = 0);
    /// Executes one instruction on whichever CPU currently owns the bus,
    /// completing a pending handoff first if one is due (see .cpp). Returns
    /// that CPU's own step() cycle count.
    int step();

    // ── Clock domains ────────────────────────────────────────────────────
    //
    // The two CPUs run off different crystals and their step() costs are
    // NOT interchangeable. `kTStateHz` is this machine's canonical unit of
    // emulated time: SC-7852 T-states at 3.58 MHz
    // (Ref/CPU/PC-1600-SC7852-Z80.md §2.1). `kLH5803Hz` is the LH-5803's basic
    // clock phi-OS on pin 4 -- a real PC-1600 number, but explicitly *not*
    // the Z-80 core clock; §2.1 warns about exactly this confusion, and
    // conflating the two runs the machine 2.75x too slow.
    //
    // Everything that measures emulated time derives from kTStateHz rather
    // than restating it: the timer periods below, runCycles()'s budget, and
    // the app's frame pacing (MachineController::clockHz()).
    static constexpr uint32_t kTStateHz = kPC1600TStateHz;
    static_assert(CE1600FCard::kTStateHz == kTStateHz, "CE1600FCard times seeks in SC7852 T-states");
    static constexpr uint32_t kLH5803Hz = kPC1600PhiOsHz;

    /// Converts a cycle count returned by whichever CPU owned the bus into
    /// this machine's canonical T-state unit. SC-7852 counts pass through;
    /// LH-5803 cycles are scaled by the clock ratio (rounded to nearest).
    static constexpr uint64_t toTStates(uint64_t cycles, bool sc7852Owned) {
        return sc7852Owned ? cycles
                           : (cycles * kTStateHz + kLH5803Hz / 2) / kLH5803Hz;
    }

    /// Runs until `maxCycles` **T-states** (see kTStateHz) have been
    /// consumed across both CPUs combined, returning the number actually
    /// consumed. A step-and-sum loop that returns early on a debugger stop
    /// (see consumeDebugStop()). Each step counts the T-states step()
    /// charged the shared clocks, so the budget and the clocks can't drift
    /// apart.
    uint64_t runCycles(uint64_t maxCycles);

    // ── Debugger stops ────────────────────────────────────────────────────
    // step() and runCycles() latch a stop when either CPU parks on a PC
    // breakpoint (step() returns 0 then, without advancing any clock) or
    // completes an instruction that hit a memory watch; runCycles() then
    // returns early. CPU 1 = the Z-80, 2 = the LH5803. Cleared by a reset.
    DebugStop consumeDebugStop() { return m_debugStop.consume(); }
    /// Memory watches of one CPU (each checks its own data accesses in its
    /// own address space); nullptr turns its checking off. Not owned.
    void setWatches(int cpu, calcu::debugger::WatchSet* watches) {
        if (cpu == 1) {
            m_z80Watches = watches;
            m_sc7852.setWatches(watches);
        } else {
            m_lh5803Watches = watches;
            m_lh5803.setWatches(watches);
        }
    }

    // ── ROM loading ────────────────────────────────────────────────────
    bool loadBank0(const uint8_t* lower, size_t lowerSize, const uint8_t* upper, size_t upperSize) {
        return m_z80Mem.loadBank0(lower, lowerSize, upper, upperSize);
    }
    bool loadBank3Rom(const uint8_t* data, size_t size) { return m_z80Mem.loadBank3Rom(data, size); }
    bool loadBank3bRom(const uint8_t* data, size_t size) { return m_z80Mem.loadBank3bRom(data, size); }
    bool loadBank6Rom(const uint8_t* data, size_t size) { return m_z80Mem.loadBank6Rom(data, size); }
    bool loadLH5803Rom(const uint8_t* data, size_t size) { return m_lh5803Mem.loadROM(data, size); }

    // ── CE-1600P plotter (60-pin system bus) ─────────────────────────────
    //
    // `PC1600-P1-B4-CE1600P-{new,old}.bin`/`PC1600-P1-B5-CE1600P-OR-F-{new,old}.bin` are confirmed CE-1600P ROM (see
    // roms/README.md) -- `attachCE1600P` builds a card, loads both halves,
    // and attaches it to `m_z80Mem.systemBus()`; PC1600Memory offers Page B
    // banks 4-7 and I/O ports 0x70-0x9F to that bus.
    //
    // The CE-1600F floppy docks onto the CE-1600P and cannot run
    // standalone (its driver lives in the CE-1600P's own bank-5 ROM), so
    // the two attach/detach as a union: `attachCE1600P` always also builds
    // a `CE1600FCard` (empty drive -- no disk) and chains it onto the same bus; `detachCE1600P` tears down
    // both together. There is no separate floppy attach/detach entry
    // point -- only disk *image* selection (`ce1600fLoadImage` etc.) is
    // independent of attach/detach.
    bool attachCE1600P(const uint8_t* rom1, size_t rom1Size,
                        const uint8_t* rom2, size_t rom2Size);
    void detachCE1600P();
    bool ce1600pAttached() const { return m_ce1600pCard != nullptr; }
    /// The CE-1600P's paper output, nullptr while it is not plugged in.
    sharp::PlotterPaperOutput* ce1600pPaperOutput();

    /// Empty when no plotter is attached.
    std::vector<std::string> drainCE1600PEvents();

    // ── CE-1600F floppy (attached as a union with CE-1600P, above) ──────
    //
    // CE1600FCard's image/revision state is written from inside step() on
    // every data-register access. No-op/empty-returning when no floppy is
    // attached.
    bool ce1600fAttached() const { return m_ce1600fCard != nullptr; }
    std::vector<uint8_t> ce1600fDiskImage() const;
    uint64_t ce1600fRevision() const;
    void ce1600fEject();         // leaves the drive empty
    bool ce1600fHasDisk() const;
    bool ce1600fLoadImage(const uint8_t* data, size_t size);  // live hot-swap, no power-cycle needed
    /// 0 = side A, 1 = side B -- the software analogue of ejecting and
    /// flipping the physical disk (CE1600FCard::setSide()'s own comment).
    /// A no-op when no floppy is attached.
    int ce1600fSide() const;
    void ce1600fSetSide(int side);
    /// The "green lamp" (drive-active indicator) -- see CE1600FCard::
    /// motorOn(). False when no floppy is attached.
    bool ce1600fMotorOn() const;

    // ── Cassette recorder (CE-152 on the CE-1600P's or the CE-150's jacks)
    //
    // The recorder outlives attach/detach of the interface: arm it with a
    // WAV to play (CLOAD) or a file to record into (CSAVE); it moves only
    // while the interface's remote relay runs it, in emulated time. A
    // recording is saved each time the motor stops.
    bool tapePlay(const std::string& path, std::string& error);
    void tapeRecord(const std::string& path);
    bool tapeEject(std::string* error = nullptr);
    calcu::peripherals::TapeDeck::Status tapeStatus() const;
    /// Why the last automatic save (at a motor stop) failed, once; empty if
    /// it didn't (calcu::peripherals::TapeDeck::takeLastError()).
    std::string tapeTakeLastError();
    /// Direct access, for the core and its tests.
    calcu::peripherals::TapeDeck& tapeDeck() { return m_tapeDeck; }

    // ── Host-directory drive S3: / Y: (60-pin system bus, page-1 bank 7) ─
    //
    // Calc-U-1600's own peripheral (PC1600HostDriveCard): a host directory
    // as a PC-1600 file device. Independent of the CE-1600P; both share the
    // bus. Attach/detach like any peripheral with the machine off -- the
    // ROM's SCANMODS only finds the module at power-on/reset. Changing the
    // directory of an attached drive is a live media swap.
    bool attachHostDrive(const uint8_t* rom, size_t romSize, const std::filesystem::path& dir);
    void detachHostDrive();

    // ── Bus ROMs (preset `bus-rom:`, Connector/BusRomCard.hpp) ───────────
    //
    // A plain ROM on the 60-pin connector, decoded like the Z-80's page-B
    // banks (PC1600BusRomCard) or like the LH5803's peripherals
    // (BusRomCard), in front of every other card, so a rebuilt ROM shadows
    // a bundled one (e.g. the host drive's bank 7). Kept for the machine's
    // lifetime; a preset builds a fresh machine.
    void attachBusRom(std::unique_ptr<SystemBusCard> card);
    void detachBusRoms();
    bool hostDriveAttached() const;
    void setHostDriveDirectory(const std::filesystem::path& dir);
    std::filesystem::path hostDriveDirectory() const;

    // ── CE-150 plotter (LH5803 side, MODE 1) ────────────────────────────
    //
    // The PC-1500's CE-150 attached to the PC-1600's LH5803 compatibility
    // CPU: its ROM window (LH5803 0xA000-0xBFFF, PV=0) and LH5810 block
    // (LH5803 ME1 0xB008-0xB00F) are served by the same Ce150Card the
    // PC-1500 uses, plugged into PC1600Memory::systemBus() (the 60-pin
    // connector, where it answers the LH5803's cycles). Mutually exclusive
    // with the CE-1600P (one plotter at a time) -- attaching one detaches
    // the other. A chip/machine reset re-anchors the card but
    // leaves it attached (like the CE-1600P). Its cassette recorder is the
    // machine's tape deck (MODE 1 CLOAD/CSAVE through the CE-150's ROM).
    bool attachCE150(const uint8_t* rom, size_t romSize); // 8192 bytes
    void detachCE150();
    bool ce150Attached() const { return m_ce150Card != nullptr; }
    Ce150Card* ce150Card() { return m_ce150Card.get(); } // direct access -- core and tests

    sharp::PlotterPaperOutput* ce150PaperOutput();   // nullptr while not plugged in
    std::vector<std::string> drainCE150Events();

    // ── CE-158 RS-232C / Centronics interface (LH5803 side, MODE 1) ──────
    //
    // The PC-1500's CE-158 on the LH5803: ROM at LH5803 0x8000-0x9FFF with
    // PV=1 (PU-banked), LH5811 / UART / interrupt-ID blocks in ME1
    // 0xD000-0xDFFF (see Ce158Card). Coexists with the CE-150; cannot be
    // used with the CE-1600P (Machine Overview: "CE-158 and CE-162E cannot
    // connect to the CE-1600P"), so attaching one detaches the other. Its
    // UART is paced in SC7852 T-states. The serial link set with
    // setCE158SerialLink() is kept across detach/attach.
    bool attachCE158(const uint8_t* rom, size_t romSize); // 16384 bytes
    void detachCE158();
    bool ce158Attached() const { return m_ce158.attached(); }
    Ce158Card* ce158Card() { return m_ce158.card(); }    // direct access -- core and tests
    void setCE158SerialLink(SerialLink* link);             // non-owning
    std::vector<uint8_t> drainCE158ParallelOutput();

    // ── Access (debug / tests) ───────────────────────────────────────────
    SC7852&       sc7852() { return m_sc7852; }
    const SC7852& sc7852() const { return m_sc7852; }
    LH5803&       lh5803() { return m_lh5803; }
    const LH5803& lh5803() const { return m_lh5803; }
    PC1600Bank&   bank() { return m_bank; }
    const PC1600Bank& bank() const { return m_bank; }
    PC1600Memory& memory() { return m_z80Mem; }
    const PC1600Memory& memory() const { return m_z80Mem; }
    /// The LH5803's memory view -- its 0000-3FFF window aliases the Z-80's
    /// 8000-BFFF (Slot 1/2), so a slot card is visible through both.
    LH5803SharedMemory& lh5803Memory() { return m_lh5803Mem; }
    const LH5803SharedMemory& lh5803Memory() const { return m_lh5803Mem; }
    PC1600BusArbiter& busArbiter() { return m_arbiter; }
    bool sc7852Owns() const { return m_arbiter.sc7852Owns(); }

    // ── Serial port (RS-232C peer behind the TC8576F) ───────────────────
    //
    // Attach / detach the host-side peer for the PC-1600's serial port.
    // Non-owning: the caller owns the SerialLink and must keep it alive
    // until it detaches (`setSerialLink(nullptr)`) or the machine is
    // destroyed. `nullptr` restores the standalone no-peer
    // behaviour. A chip/machine reset does not clear the attachment.
    void setSerialLink(SerialLink* link);
    SerialLink* serialLink() const { return m_z80Mem.uart().serialLink(); }

    // ── Keyboard / display ────────────────────────────────────────────
    //
    // keyboard()/display() are direct access (like PC1500Machine's
    // cpu()/memory()); the machine interface's keys and display go
    // through pressKey/releaseKey/setOnKeyPressed/displaySnapshot below.
    PC1600Keyboard&       keyboard() { return m_z80Mem.keyboard(); }
    const PC1600Keyboard& keyboard() const { return m_z80Mem.keyboard(); }
    PC1600Display&        display() { return m_z80Mem.display(); }
    const PC1600Display&  display() const { return m_z80Mem.display(); }

    /// Named-key vocabulary per PC1600Keyboard::keyFromName. Unknown names
    /// are silently ignored, matching PC1500Machine's own pressKey/
    /// releaseKey convention.
    void pressKey(const std::string& name);
    void releaseKey(const std::string& name);
    /// The ON/BREAK key. While the machine runs it is BREAK (the ROM polls
    /// its latch); while the system is off its rising edge powers it on.
    void setOnKeyPressed(bool pressed);
    /// True while the sub-CPU has the system switched off (after the ROM's
    /// OFF / auto power-off sequence). Only the always-on parts advance:
    /// the sub-CPU's clock and timers, the LCD and RAM contents stay.
    bool isPoweredOff() const {
        return !m_z80Mem.subCpu().systemOn();
    }
    /// A point-in-time copy of the display's pixel state -- safe to read on
    /// a different thread while the emulation loop is mid-step() (see
    /// PC1600DisplaySnapshot's own doc comment).
    PC1600DisplaySnapshot displaySnapshot() const;

    /// Buzzer audio (mono int16 PCM at audioSampleRate()) produced from the
    /// OPC 18H drive line as emulated time advances. See PiezoSampler and
    /// PC1600Memory::m_opc. drainAudio() moves up to `max` of the oldest
    /// samples into `out`.
    size_t drainAudio(int16_t* out, size_t max) {
        return m_z80Mem.piezo().drain(out, max);
    }
    void discardAudio() {
        m_z80Mem.piezo().discard();
    }
    int audioSampleRate() const { return calcu::machine::PiezoSampler::kDefaultSampleRate; }

    /// T-states consumed since the machine was built (both CPUs and the
    /// switched-off time alike); no reset clears it. The tick count of the
    /// machine interface.
    uint64_t elapsedTStates() const { return m_elapsedTStates; }

    /// Key readiness (A of docs/developer/Idle.md): the last
    /// kReadyFramesNeeded whole 60 Hz frames (counted from the build) each
    /// took keys -- CK0 on, and the ROM waiting in KEYGET or a program reading
    /// a key (KEYGETR, KEYDIRECT) -- and the system is on. Any reset starts the
    /// count again.
    static constexpr int kReadyFramesNeeded = 15;
    bool keyReady() const { return m_z80Mem.subCpu().systemOn() && m_readyFrames >= kReadyFramesNeeded; }

    // ── Memory-slot connectors ───────────────────────────────────────
    // A card plugs in pin-for-pin; MemorySlotConnector drives the PC-1600
    // bay's pins (see core/Connector/MemorySlotConnector.hpp).
    void attachSlot1Card(std::unique_ptr<ExpansionCard> card) { m_z80Mem.attachSlot1Card(std::move(card)); }
    void attachSlot2Card(std::unique_ptr<ExpansionCard> card) { m_z80Mem.attachSlot2Card(std::move(card)); }
    void detachSlot1() { m_z80Mem.detachSlot1(); }
    void detachSlot2() { m_z80Mem.detachSlot2(); }
    bool slot1Attached() const { return m_z80Mem.slot1Attached(); }
    bool slot2Attached() const { return m_z80Mem.slot2Attached(); }

    /// Writes `data` starting at `address` on the Z-80 (SC7852) side, on
    /// whichever page/bank is currently selected -- a direct, non-BASIC
    /// memory-poke path (see PC1600BasicLoader for
    /// loading a BASIC program instead). Returns false, writing nothing,
    /// if any byte in the range would land on ROM or an open-bus/
    /// unattached region -- an all-or-nothing check up front, not a
    /// partial write on failure. Writes take the host path (poke()), and
    /// a byte a card claims but doesn't keep (read-only module RAM, mask
    /// ROM) restores the range and also returns false.
    bool pokeMemory(uint16_t address, const uint8_t* data, size_t size);

    // ── Debug reads ─────────────────────────────────────────────────────────
    //
    // For the debug panel's "Pointers" / "Dump Mem" buttons and the loaders
    // (reached above the core through the library's inspector kind and
    // the c1600.loader-memory kind).

    /// One byte, read through the currently-selected banks (Port 31H/28H/3DH
    /// state as-is) -- same semantics as PC1500Machine::debugPeek().
    uint8_t debugPeek(uint16_t addr);

    /// MODE 1 (PC-1500 compatible) is on: BMODE (F1BCH) bit 6. The loaders
    /// read it to decide the keyword table and the address space.
    bool mode1();
    /// The BASIC program has ended (docs/developer/Idle.md): the editor waits
    /// in KEYGET (KEYWK2 F07AH bit 2) with BUSY off (F64EH bit 0), in direct
    /// mode (CURLINE F89CH 0), not for INPUT or a PRINT stop (INTFLG F88AH
    /// bits 5, 6). MODE 1 is the same: the Z-80 runs BASIC in both modes.
    bool programEnded() const override;
    /// The idle signals besides key readiness and the program's end
    /// (docs/developer/Idle.md): a tape or COM1:/COM2: awaited with nothing
    /// on its way; the CE-1600F's motor keeps the machine busy.
    bool awaitsMedium() const override;
    std::vector<std::string> busyWith() const override;
    /// The CE-1600P's tape loader waited for an edge in this frame or the
    /// last, and the cassette does not play (none in, the motor off, at its end).
    bool tapeAwaited() const;
    /// CRCVA waited on an empty ring in this frame or the last (the loop of
    /// the OLD or the NEW ROM).
    bool receiveWaitSeen(bool oldRom) const;
    /// The selected program area, TITLE (F1D5H): 0 = S0, 1 = S1, 2 = S2.
    int programAreaTitle();

    /// True while SC7852 owns the bus -- false means the OFF-key/auto-
    /// power-off handoff has parked the machine on the LH5803 side (see
    /// `sc7852Owns()` above, whose state this reflects), for a caller that
    /// polls for the machine having finished powering down.
    bool debugSc7852Owns();

    /// The fixed internal 16 KB RAM (page D bank 0, Z-80 C000-FFFF) copied
    /// into `out` (which must hold kInternalRamSize bytes) -- the live
    /// state, read directly, no bank-register games.
    static constexpr size_t kInternalRamSize = 0x4000;
    void debugCopyInternalRam(uint8_t* out);

    /// Loader writes regardless of the current page-C bank state, for the
    /// fast loaders that scatter a program across module banks + internal
    /// RAM. Return false,
    /// writing nothing, unless every byte lands in RAM.
    /// debugWriteInternalRam(): `off` 0..kInternalRamSize into the internal
    /// RAM's backing store. debugWriteSlotBus(): Z-80 `addr` ($8000-$BFFF)
    /// in global `bank` 0-3, through the slot's pins
    /// (PC1600Memory::slotBusWrite), so the card's own wiring applies.
    bool debugWriteInternalRam(size_t off, const uint8_t* data, size_t n);
    bool debugWriteSlotBus(int bank, uint16_t addr, const uint8_t* data, size_t n);
    /// Whether debugWriteSlotBus() would store [addr, addr + n).
    bool debugSlotBusWritable(int bank, uint16_t addr, size_t n);

    /// The entire backing store of the card in Slot `slot` (1 or 2) --
    /// every bank / vertical bank concatenated ascending
    /// (ExpansionCard::debugImage()); empty when the slot is empty or the
    /// card exposes no readable storage. For the debug "Dump Mem" contents
    /// view, which chunks it into 16 KB bank rows.
    std::vector<uint8_t> debugSlotImage(int slot);

    /// What a CPU page currently decodes to, for the inspector's Z80 view.
    /// Mirrors PC1600Memory::read()'s branch set: the fixed ROMs, the two
    /// slot windows, and `BusCard`, a card on the 60-pin system bus that
    /// answers page B banks 4-7 (CE-1600P, host drive, a preset bus ROM).
    enum class PageTarget : uint8_t {
        OpenBus = 0,
        SystemRomLo,   // Bank 0 lower 16 KB (page A)
        SystemRomHi,   // Bank 0 upper 16 KB (page B bank 0)
        Bank3Rom,      // page B bank 3, Port 3DH b2 set
        Bank3bRom,     // page B bank 3, Port 3DH b2 clear (hidden BASIC ROM)
        Bank6Rom,      // ROM IV, page C bank 6
        BusCard,       // page B banks 4-7, a 60-pin card (DebugBankState::busCard)
        InternalRam,   // fixed internal 16 KB, page D bank 0
        Slot1,
        Slot2,
    };

    /// Bank / slot-mapping register state for the debug "Dump Mem" panel --
    /// its header (which slot each page-C bank routes to, the SLOT1MAP /
    /// SLOT2MAP gate-array remap, the Slot 2 vertical bank), its per-column
    /// labels (`slotNCardBank`), and its live address-map view (`target` /
    /// `slotmapRedirect`, one entry per CPU page A/B/C/D). A snapshot of
    /// plain values, like debugPeek() -- no references into live state.
    struct DebugBankState {
        uint8_t port31{0};   // IOW MAP -- the page A/B/C/D bank-select register
        uint8_t port28{0};   // last OUT (28H) -- Slot 2 vertical-bank select
        uint8_t port3c{0};   // SLOT1MAP / SLOT2MAP gate-array control
        uint8_t pageABank{0}, pageBBank{0}, pageCBank{0}, pageDBank{0};
        uint8_t slot2MapMode{0};      // PC1600Bank::slot2MapMode(): 0 default / 1 / 2
        bool    slot1MapRemapped{false}; // Port 3CH b2 -- PC1600Bank::slot1MapActive()
        bool    hiddenBasicRom{false};   // Port 3DH b2 clear -> hidden Bank 3b BASIC ROM
        int     slot1CardBank{-1};    // the module's OWN latched bank, -1 = none / unbanked
        int     slot2CardBank{-1};
        int     slot1CardBankCount{-1}; // the module's total bank count, -1 = none / unbanked
        int     slot2CardBankCount{-1};
        PageTarget target[4]{};       // A,B,C,D -- what each page decodes to right now
        bool    slotmapRedirect[4]{}; // A,B,C,D -- true when a SLOTMAP rewrite is live for that page
        std::string busCard;          // page B's card when target[1] == BusCard
    };
    DebugBankState debugBankState();
    /// debugBankState() for a const caller (debugInspect()).
    DebugBankState inspectBankState() const;

    /// Runs `view(*this)` and returns its result: one consistent snapshot
    /// for the inspector (core/Debug/Inspect), which reads through the const
    /// accessors and the inspect*() calls only.
    template <class F>
    auto debugInspect(F&& view) const {
        return view(*this);
    }

    // ── Trace: both CPUs' rings drain into one trace file, tagged by cpuId ──
    //
    // The trace records capture a full instruction trace entirely inside
    // the Core -- step() drains both rings into them.

    // The app's trace (the c1600.trace-records kind): the same
    // records, kept in a buffer until the library's trace session takes
    // them (whole records, at most a budget). endTraceRecord() drains what is
    // left and writes SESSION_END; endTraceRecords() turns recording off.
    bool beginTraceRecords(uint32_t flags);
    bool takeTraceRecords(std::vector<uint8_t>& out, uint64_t budget) {
        return m_traceFile ? m_traceFile->take(out, budget) : true;
    }
    void endTraceRecord();
    void endTraceRecords();

private:
    // ---- The model's part of SharpMachine ----
    calcu::machine::Ticks runCore(calcu::machine::Ticks n) override { return runCycles(n); }
    sharp::SharpDebugging* sharpDebugging() override { return m_debugging.get(); }
    bool coreSwitchedOff() const override { return isPoweredOff(); }
    bool coreKeyReady() const override { return keyReady(); }
    void coreKey(const std::string& id, bool down) override;
    void coreOnKey(bool down) override { setOnKeyPressed(down); }
    /// Simple reset -- the PC-1600 manual's lighter reset level: restart
    /// the CPUs but keep internal RAM (BASIC program, variables, IOCS work
    /// area), so the boot ROM takes its warm path and nothing is lost.
    /// Used on hardware to break out of a hung machine-language program.
    void coreReset() override;
    /// ALL RESET -- the deeper level: wipe internal RAM first, so the boot
    /// ROM runs full cold init, exactly as after a power loss. The cold
    /// init re-zeroes the calendar clock; re-seed it afterwards with
    /// seedClock().
    void coreColdBoot() override;
    ExpansionCard* moduleIn(const calcu::machine::PlaceName&) override;
    void corePlug(const calcu::machine::PeripheralRequest&, const calcu::machine::PeripheralDescriptor&) override;
    void coreUnplug(const calcu::machine::PlaceName&, const calcu::machine::PeripheralId&) override;
    void offer(std::vector<Offered>&, const std::vector<calcu::machine::PlugEntry>&) override;
    std::optional<std::string> modelRefusal(const calcu::machine::PeripheralRequest&,
                                            const std::optional<calcu::machine::PeripheralId>&) const override;
    // The records: the SC7852 and the LH5803, the bank selection, the memory
    // with its chips, the bus arbiter, the timers, the emulated time, the
    // cassette deck, the modules and every card, then the serial lines and
    // the cassette place. The debugger's own state is not in it.
    void coreSaveState(sharp::StateWriter&) const override;
    void coreRestoreState(sharp::StateReader&) override;
    template <class Io>
    void stateIo(Io& io);


    /// Bodies of the public detach calls (the *Locked names are from when
    /// the class had a lock; it has none).
    void detachCE1600PLocked();
    void detachHostDriveLocked();
    void detachCE150Locked();
    void detachCE158Locked();

    /// Shared body of coreReset()/coreColdBoot().
    void resetLocked();

    PC1600Bank m_bank;
    PC1600Memory m_z80Mem;
    SC7852 m_sc7852;
    DebugStopLatch m_debugStop;
    calcu::debugger::WatchSet* m_z80Watches{nullptr};
    calcu::debugger::WatchSet* m_lh5803Watches{nullptr};
    LH5803SharedMemory m_lh5803Mem;
    LH5803 m_lh5803;
    PC1600BusArbiter m_arbiter;

    calcu::peripherals::TapeDeck m_tapeDeck{double(kPC1600TStateHz)}; // see tapePlay()
    std::unique_ptr<CE1600PCard> m_ce1600pCard; // see attachCE1600P()
    uint64_t m_elapsedTStates{0};                 // see elapsedTStates()
    // keyReady(): the frame grid since the build and how many frames in a
    // row were ready.
    static constexpr int kReadyFrameTStates = static_cast<int>(kTStateHz / 60);
    int m_readyFrameAccum{0};
    int m_readyFrames{0};
    bool m_keyReadInFrame{false};   // KEYGETR or KEYDIRECT entered in this frame (not in the state record)
    struct MediumWaits {
        bool tape = false, receiveNew = false, receiveOld = false;
    };
    MediumWaits m_mediumWaits, m_lastMediumWaits;   // this frame and the last (not in the state record)
    void noteTapeWait(uint16_t pc);
    void noteReceiveWait(uint16_t pc);
    std::unique_ptr<CE1600FCard> m_ce1600fCard; // union-attached with m_ce1600pCard
    std::unique_ptr<PC1600HostDriveCard> m_hostDriveCard; // see attachHostDrive()
    std::vector<std::unique_ptr<SystemBusCard>> m_busRoms; // see attachBusRom()
    std::unique_ptr<Ce150Card> m_ce150Card;     // see attachCE150() -- LH5803-side plotter (MODE 1)
    Ce158Port m_ce158;                          // see attachCE158() -- LH5803-side interface (MODE 1)


    // ── The trace records -- see beginTraceRecords() ─────────────────────
    std::unique_ptr<PC1500TraceFile> m_traceFile;
    uint32_t m_traceDrainCounter{0};
    // Sized to match LH5801's 512-entry ring so one drain empties it; the
    // SC7852 ring is far larger but is drained often enough (every
    // kTraceDrainInterval < 512 instructions) that 512 covers the common
    // case, and PC1500TraceFile::writeGap() covers the pathological one.
    static constexpr uint32_t kTraceDrainBufFrames = 512;
    static constexpr uint32_t kTraceDrainInterval = 256;
    CpuFrame m_lhTraceDrainBuf[kTraceDrainBufFrames];
    Z80CpuFrame m_z80TraceDrainBuf[kTraceDrainBufFrames];
    /// Advance everything that runs off the shared clock regardless of
    /// which CPU owns the bus: RTC, buzzer, UART, sub-CPU, display and the
    /// CE-158. step() calls it from both branches with the T-states just
    /// spent.
    void advanceSharedClocks(int tstates);

    /// Drain both CPU trace rings into m_traceFile; only while
    /// m_traceFile is set. Cross-ring order is per-drain,
    /// not globally chronological -- the cpuId tag disambiguates, and
    /// tools/read_trace.py already handles the interleave.
    void pumpTraceFile();
    /// step() hook: drain the rings into the file every kTraceDrainInterval
    /// instructions while a headless capture is active. (step() is where both step() and runCycles() converge, so
    /// this one call site covers both.)
    void maybeDrainTrace() {
        if (m_traceFile && ++m_traceDrainCounter >= kTraceDrainInterval) {
            pumpTraceFile();
            m_traceDrainCounter = 0;
        }
    }

    // Sub-CPU 1/64s timer pulse (port 32H bit 4) -- a free-running, 50%-duty
    // 64 Hz square wave confirmed by Systemhandbuch §7.3/§7.4 (see
    // PC1600Memory::setTimer64Bit()'s own comment), modeled here as a
    // T-state accumulator against the SC-7852's own 3.58 MHz crystal
    // (Ref/CPU/PC-1600-SC7852-Z80.md §2.1) since that's the domain the ROM's
    // polling loop actually observes it in -- accumulates only SC7852
    // T-states; while the LH5803 owns the bus its cycles are converted to
    // T-states (toTStates()) and advance it the same way, so the pulse runs
    // on as it does on the hardware. advanceTimer64().
    // The half period is kTStateHz / 128 = 27968.75 T-states. The
    // accumulator counts quarter T-states so it can hold that exactly.
    // Rounding it to 27969 made the 64 Hz signal drift against anything
    // counted in whole seconds.
    static constexpr int kTimer64AccumScale = 4;
    static constexpr int kTimer64HalfPeriodScaled = kTStateHz * kTimer64AccumScale / 128;
    static_assert(kTStateHz * kTimer64AccumScale % 128 == 0, "64 Hz half period must be exact");
    int m_timer64Accum{0};
    bool m_timer64State{false};
    /// Advances the 64 Hz pulse (PB5, the INT4 cause, the sub-CPU's 0.5 s
    /// tick) by `tstates`, from either bus-ownership branch of step().
    void advanceTimer64(int tstates);
    // System power (SubCpu doc §4) is the sub-CPU's systemOn(). While it
    // has VCC off, step() advances only the always-on clocks,
    // kOffSliceTStates at a time, until a power-on source fires; power-on
    // is a reset with a cause.
    static constexpr int kOffSliceTStates = 256;
    void powerOnLocked();
    /// The body of step(); `tstates` receives what the step charged
    /// the shared clocks (0 when parked on a breakpoint).
    int stepLocked(uint64_t* tstates);

    // The sub-CPU's 0.5 s tick. Its interrupt line (Z7 -> INT6, port 32H
    // bit 6) and the other events that drive it -- the 1 s tick and the
    // wake-up / alarm timers, compared at each minute carry -- live in
    // PC1600SubCpu (Ref/CPU/PC-1600-SubCPU-LU57813P.md §5).
    //
    // Both signals come out of the sub-CPU's one divider chain, so 0.5 s is
    // exactly 64 edges (32 periods) of the 64 Hz signal, at a fixed phase
    // against it. Here it fires on a falling edge. The exact phase isn't
    // known from any source, and nothing observed so far depends on it.
    static constexpr int kTimer64EdgesPerHalfSecond = 64;
    int m_timer64EdgeCount{0};

    // LU-57813P real-time clock: one calendar second per second of
    // emulated time. Same accumulator shape as the two timers above, but
    // -- unlike them -- fed from *both* bus-ownership branches of step()
    // (SC7852 T-states normally, LH5803 T-states while the OFF-key/
    // auto-power-off shutdown has handed it the bus), matching the real
    // chip's always-powered VGG rail: the calendar clock never freezes
    // just because a given CPU isn't the one stepping. So the emulated
    // clock tracks emulated wall-time, not just SC7852 CPU time, and a
    // seeded time drifts only if the host cannot hold the emulation at
    // real speed (exactly as a real PC-1600 drifts against its own
    // crystal). The clock itself lives in PC1600SubCpu; this only paces
    // PC1600SubCpu::tickOneSecond().
    static constexpr int kRtcPeriodTStates = kTStateHz; // 1 s
    int m_rtcAccum{0};

    struct Kinds;   // the capability objects (PC1600Machine.cpp)
    SerialPortCapability m_rs232c;      // the TC8576F's peer (component rs232c)
    SerialPortCapability m_ce158Port;   // the CE-158's UART peer; kept across detach and attach
    std::unique_ptr<Kinds> m_kinds;
    std::unique_ptr<sharp::SharpDebugging> m_debugging;   // the debugger: after the core, gone before it
};
