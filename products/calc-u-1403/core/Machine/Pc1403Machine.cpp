#include "Machine/Pc1403Machine.hpp"

#include "Ce140f/HostFolderVolume.hpp"
#include "Machine/Catalogue1403.hpp"
#include "files/Files.hpp"

using namespace calcu::machine;

namespace c1403 {

namespace {

// The key scan routine of the CPU ROM [ROM:pc1403/introm.bin@0E68]: while the
// ROM keeps calling it, it reads the keyboard as input.
constexpr std::uint16_t kKeyScan = 0x0E68;
// Ready for this long after the last scan (the ROM scans several times a second).
constexpr Ticks kScanWindow = Board1403::kCyclesPerSecond / 20;
// A switched-off machine advances in steps of 2 ms.
constexpr int kOffStep = static_cast<int>(Board1403::kCyclesPerSecond / 500);
const CapabilityId kControlsId{"keyboard/controls"};
const CapabilityId kProgramMemoryId{"cpu/program-memory"};
const CapabilityId kHostDriveFolderId{"host-drive/host-drive-folder"};
const CapabilityId kDriveLogId{"host-drive/c1403.drive-log"};

std::span<const std::uint8_t> spanOf(const std::vector<std::uint8_t>* v) {
    return v ? std::span<const std::uint8_t>(*v) : std::span<const std::uint8_t>();
}

} // namespace

Pc1403Machine::Pc1403Machine(MachineDescriptor d, std::size_t ramBytes, std::uint16_t traceModel,
                             const std::array<const std::vector<std::uint8_t>*, 5>& images)
    : Sc61860Machine(std::move(d), std::nullopt, traceModel), board_(ramBytes), memory_(board_, ramBytes),
      controls_(controls(), [this](const ControlId&, bool on) { powerSwitch(on); }) {
    board_.loadRoms(spanOf(images[0]), {spanOf(images[1]), spanOf(images[2]), spanOf(images[3]), spanOf(images[4])});
    board_.coldStart();
    controls_.restore({SwitchPosition{ControlId{kPowerSwitch}, true}});   // a new machine is switched on
}

std::vector<ControlDescriptor> Pc1403Machine::controls() {
    return {ControlDescriptor{ControlId{kPowerSwitch}, ControlForm::Switch, "POWER"}};
}

std::vector<CapabilityEntry> Pc1403Machine::capabilities() const {
    std::vector<CapabilityEntry> out = Sc61860Machine::capabilities();
    out.push_back(CapabilityEntry{calcu::peripherals::Controls::kKind, kControlsId, ComponentOwner{ComponentId{"keyboard"}}});
    out.push_back(CapabilityEntry{ProgramMemory::kKind, kProgramMemoryId, ComponentOwner{ComponentId{"cpu"}}});
    if (hostDriveEntry_) {
        const PeripheralOwner owner{hostDriveEntry_->peripheral, hostDriveEntry_->place};
        out.push_back(CapabilityEntry{calcu::media::HostDriveFolder::kKind, kHostDriveFolderId, owner});
        out.push_back(CapabilityEntry{DriveLog::kKind, kDriveLogId, owner});
    }
    return out;
}

Capability* Pc1403Machine::capability(const CapabilityId& id) {
    if (id == kControlsId) return &controls_;
    if (id == kProgramMemoryId) return &memory_;
    if (hostDrive_ && id == kHostDriveFolderId) return &folderFace_;
    if (hostDrive_ && id == kDriveLogId) return &logFace_;
    return Sc61860Machine::capability(id);
}

// ── The host drive ──────────────────────────────────────────────────────

Pc1403Machine::HostDrive::HostDrive()
    : drive([this](const std::string& line) {
          lines.push_back(line);
          if (line.find(Ce140fDrive::meaning(Ce140fDrive::kIoError)) != std::string::npos) ioFailed = true;
      }) {}

void Pc1403Machine::HostDrive::setFolder(const std::string& f) {
    folder = f;
    drive.insert(f.empty() ? nullptr : std::make_unique<HostFolderVolume>(calcu::files::toPath(f)));
}

std::vector<std::string> Pc1403Machine::LogFace::take(bool& ioFailed) {
    ioFailed = d->ioFailed;
    d->ioFailed = false;
    std::vector<std::string> out;
    out.swap(d->lines);
    return out;
}

Plugged Pc1403Machine::plugged() const {
    Plugged p;
    if (hostDriveEntry_) {
        p.byPlace.push_back(*hostDriveEntry_);
        p.byConnector.push_back(ConnectorPlugs{PlacePath{}, ConnectorId{kPort11}, {*hostDriveEntry_}});
    }
    return p;
}

void Pc1403Machine::plug(PeripheralRequest req, const PeripheralDescriptor&, TickRate) {
    if (req.peripheral.value != calcu::media::kHostDrive) return;
    hostDrive_ = std::make_unique<HostDrive>();
    folderFace_.d = logFace_.d = hostDrive_.get();
    const auto* content = dynamic_cast<const calcu::media::HostDriveRequest*>(req.content.get());
    hostDrive_->setFolder(content ? content->folder : std::string());
    hostDriveEntry_ = PlugEntry{req.place, req.peripheral, req.variant};
    board_.plugPort11(&hostDrive_->drive.wire());
}

void Pc1403Machine::unplug(const PlacePath&, const PeripheralId& id) {
    if (id.value != calcu::media::kHostDrive || !hostDrive_) return;
    board_.plugPort11(nullptr);
    hostDrive_->drive.insert(nullptr);   // open files written out
    hostDrive_.reset();
    hostDriveEntry_.reset();
    folderFace_.d = logFace_.d = nullptr;
}

ProgramMemory::Write Pc1403Machine::Memory::write(std::uint16_t a, const std::uint8_t* data, std::size_t size) {
    if (a < start_ || a + size > 0x10000) return Write{false, a < start_ ? a : 0x10000u};
    for (std::size_t i = 0; i < size; ++i) board_.write(static_cast<std::uint16_t>(a + i), data[i]);
    return Write{true, 0};
}

// OFF closes the IA7-IA8 contact, which the ROM reads in its key wait and
// then powers down (PC-1403-Ref PC-140x/PC-140x-Keyboard.md, Key wait). The
// Ref does not say how the machine wakes when the switch goes back to ON:
// modelled as the wake of the ON key (BRK), the CPU starting again at 0000
// with the RAM kept.
void Pc1403Machine::powerSwitch(bool on) {
    board_.keyboard().setPowerSwitchOff(!on);
    if (on && board_.cpu().off()) board_.cpu().powerOn();
}

void Pc1403Machine::reset() {
    board_.reset();
    scanned_ = false;
}

void Pc1403Machine::coldBoot() {
    board_.coldStart();
    scanned_ = false;
}

bool Pc1403Machine::isKeyReady() const {
    const Sc61860& cpu = board_.cpu();
    if (cpu.off()) return false;
    if (cpu.halted()) return true;
    return scanned_ && tickCount() - lastScan_ < kScanWindow;
}

int Pc1403Machine::runOne() {
    Sc61860& cpu = board_.cpu();
    if (cpu.off()) {
        if (board_.keyboard().brk()) cpu.powerOn();   // ON starts the CPU again; the RAM stays
        board_.elapse(kOffStep);
        return kOffStep;
    }
    if (cpu.pc() == kKeyScan && !cpu.halted()) {
        scanned_ = true;
        lastScan_ = tickCount();
    }
    const int n = cpu.step();
    board_.elapse(n);
    return n;
}

Sc61860Machine::Registers Pc1403Machine::registers() const {
    const Sc61860& c = board_.cpu();
    auto pair = [&](std::uint8_t lo) { return static_cast<std::uint16_t>(c.ram(lo) | (c.ram(lo + 1) << 8)); };
    return Registers{c.pc(), c.dp(), pair(Sc61860::kXL), pair(Sc61860::kYL),
                     c.ram(Sc61860::kA), c.ram(Sc61860::kB), c.ram(Sc61860::kI), c.ram(Sc61860::kJ),
                     c.p(), c.q(), c.r(), board_.bankLatch(), c.carry(), c.zero()};
}

void Pc1403Machine::codeAt(std::uint16_t pc, std::uint8_t out[3]) const {
    // Reading the bus has no side effects on this board (ROM, RAM, display, latches).
    auto& b = const_cast<Board1403&>(board_);
    for (int i = 0; i < 3; ++i) {
        const std::uint16_t a = static_cast<std::uint16_t>(pc + i);
        out[i] = a < Sc61860::kRomSize ? b.cpu().rom(a) : b.read(a);
    }
}

bool Pc1403Machine::boardKey(const std::string& name, bool down) {
    return board_.keyboard().press(name, down);
}

} // namespace c1403
