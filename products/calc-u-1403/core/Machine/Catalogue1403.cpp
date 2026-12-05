#include "Machine/Catalogue1403.hpp"

#include "Board1403/Board1401.hpp"
#include "Board1403/Board1403.hpp"
#include "Ce126p/Ce126p.hpp"
#include "Machine/Pc140xMachine.hpp"
#include "media/Cassette.hpp"
#include "media/Floppy.hpp"
#include "media/HostDriveFolder.hpp"

using namespace calcu::machine;

namespace c1403 {

namespace {

// The ROMs of the PC-1403H and the PC-1403: the SC61860A31's mask ROM and the
// four 16 KB banks, latch 08-0B. Our own PC-1403H dump, byte-identical to the PC-1403's
// (PC-1403-ROM dumps/pc1403h; md5s as roms/fetch_roms.sh checks them).
const std::vector<RomEntry> kPc1403Roms = {
    {"PC1403-INTROM.bin", RomEncoding::Binary, 0x2000, ContentUnit::Bytes, "ebc6b1f075881394720d70aa72043c9b"},
    {"PC1403-BANK08.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "6d5a89e8c84af6db69266bee8ce7d66f"},
    {"PC1403-BANK09.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "a0f6db4f046ee08f1d2d98b60b6d0d79"},
    {"PC1403-BANK0A.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "c159568f047dfb8db9c7c3ce34dc6c79"},
    {"PC1403-BANK0B.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "2cdb5ac63c5acb01b57b750ad4a9bd25"},
};

// The ROMs of the PC-1401 and the PC-1402: the SC61860A08's mask ROM and the
// 32 KB BASIC ROM at 8000 (PC-1403-ROM dumps/pc1401, PockEmul's images,
// checked on a real PC-1401 and PC-1402).
const std::vector<RomEntry> kPc1401Roms = {
    {"PC1401-CPU.bin", RomEncoding::Binary, 0x2000, ContentUnit::Bytes, "7c90426e332cdd788b90eb9e34f51769"},
    {"PC1401-BASIC.bin", RomEncoding::Binary, 0x8000, ContentUnit::Bytes, "2ab81b0c528eac2edcb74ae1265b06e2"},
};

// The ROMs of the PC-1421: the SC61860A12's mask ROM and its 32 KB BASIC ROM
// at 8000 (PC-1403-ROM dumps/pc1421).
const std::vector<RomEntry> kPc1421Roms = {
    {"PC1421-CPU.bin", RomEncoding::Binary, 0x2000, ContentUnit::Bytes, "7e64deec6ce068a516cb88b6d883b19a"},
    {"PC1421-BASIC.bin", RomEncoding::Binary, 0x8000, ContentUnit::Bytes, "bc32962825e4fce882eeeefdf3d5bced"},
};

// What every PC-140x has: the buzzer, the key matrix with its POWER switch, the
// SC61860 to debug.
MachineDescriptor commonDescriptor(const char* model, const char* cpu, std::uint32_t tickRate,
                                   const Keyboard1403::Matrix& keys, const Lcd1403::Panel& panel) {
    MachineDescriptor d;
    d.model = ModelId{model};
    d.family = ModelFamilyId{"PC-140x"};
    d.tickRate = tickRate;
    d.display = Lcd1403::descriptor(panel);
    d.hasSound = true;   // the buzzer (Board1403/Buzzer1403)
    for (const std::string& name : Keyboard1403::names(keys)) d.keys.push_back(KeyDescriptor{KeyId{name}, {}});
    d.components = {ComponentDescriptor{ComponentId{"cpu"}, cpu, Depth::Separate, std::nullopt},
                    ComponentDescriptor{ComponentId{"keyboard"}, "key matrix and POWER switch", Depth::Functional,
                                        std::nullopt}};
    d.debugTargets = {DebugTargetId{"SC61860"}};   // Debug/Sc61860Debugging
    d.controls = Pc140xMachine::controls();
    return d;
}

// The PC-1403H and PC-1403 differ only in their RAM; the ROM probes it at
// cold start.
MachineDescriptor descriptorOf(const char* model) {
    MachineDescriptor d = commonDescriptor(model, "SC61860A31", Board1403::kCyclesPerSecond, Keyboard1403::pc1403(),
                                           Lcd1403::pc1403());
    d.roms = kPc1403Roms;
    d.connectors = {ConnectorDescriptor{ConnectorId{kPort11}, "11-pin port",
                                        {PinOutDescriptor{PinOutId{kPort11PinOut}, PinOutLevel::Functional,
                                                          Takes::Chain, AfterChange::Nothing},
                                         PinOutDescriptor{PinOutId{kPort11HostDrivePinOut}, PinOutLevel::Functional,
                                                          Takes::Chain, AfterChange::Nothing},
                                         PinOutDescriptor{PinOutId{kPort11PrinterPinOut}, PinOutLevel::Functional,
                                                          Takes::Chain, AfterChange::Nothing}}}};
    // The printer first: every model has it, the drives only these two, so
    // the bar's pickers keep their places across the models.
    d.places = {PlaceDescriptor{PlaceName{kPrinterPlace}, ConnectorId{kPort11}, PinOutId{kPort11PrinterPinOut}, 1},
                PlaceDescriptor{PlaceName{kDiskDrivePlace}, ConnectorId{kPort11}, PinOutId{kPort11PinOut}, 1},
                PlaceDescriptor{PlaceName{calcu::media::kHostDrivePlace}, ConnectorId{kPort11}, PinOutId{kPort11HostDrivePinOut}, 1}};
    return d;
}

MachineDescriptor pc1403h() { return descriptorOf(kPc1403H); }
MachineDescriptor pc1403() { return descriptorOf(kPc1403); }

// The PC-1401 and PC-1402 differ only in their RAM, which the ROM probes at
// cold start; the PC-1421 has its own CPU, ROMs, keys and clock. Their
// 11-pin port has no IO1 and IO2: no drive fits it, the CE-126P does.
MachineDescriptor pc1401Generation(const char* model, const char* cpu, const Board1401::Model& board,
                                   const std::vector<RomEntry>& roms) {
    MachineDescriptor d = commonDescriptor(model, cpu, board.cyclesPerSecond, *board.keys, *board.panel);
    d.roms = roms;
    d.connectors = {ConnectorDescriptor{ConnectorId{kPort11}, "11-pin port",
                                        {PinOutDescriptor{PinOutId{kPort11PrinterPinOut}, PinOutLevel::Functional,
                                                          Takes::Chain, AfterChange::Nothing}}}};
    d.places = {PlaceDescriptor{PlaceName{kPrinterPlace}, ConnectorId{kPort11}, PinOutId{kPort11PrinterPinOut}, 1}};
    return d;
}

const RomImage* imageOf(const BuildRequest& req, const std::string& name) {
    for (const RomImage& i : req.roms)
        if (i.fileName == name) return &i;
    return nullptr;
}

MachineDescriptor pc1401() { return pc1401Generation(kPc1401, "SC61860A08", Board1401::pc1401(), kPc1401Roms); }
MachineDescriptor pc1402() { return pc1401Generation(kPc1402, "SC61860A08", Board1401::pc1402(), kPc1401Roms); }
MachineDescriptor pc1421() { return pc1401Generation(kPc1421, "SC61860A12", Board1401::pc1421(), kPc1421Roms); }

std::vector<PeripheralDescriptor> peripherals() {
    PeripheralDescriptor hostDrive;
    hostDrive.id = PeripheralId{calcu::media::kHostDrive};
    hostDrive.name = "host drive";
    hostDrive.fits = {PinOutId{kPort11HostDrivePinOut}};
    PeripheralDescriptor ce140f;
    ce140f.id = PeripheralId{kCe140f};
    ce140f.name = kCe140f;
    ce140f.fits = {PinOutId{kPort11PinOut}};
    ce140f.mediaPlaces = {
        MediaPlaceDescriptor{MediaPlaceId{kFloppyX}, calcu::media::kFloppyKind, MediaPassage::Holding, {0, 1}},
        MediaPlaceDescriptor{MediaPlaceId{kFloppyY}, calcu::media::kFloppyKind, MediaPassage::Holding, {0, 1}}};
    ce140f.components = {ComponentDescriptor{ComponentId{"drive"}, "CE-140F pocket disk drive", Depth::Functional,
                                             std::nullopt}};
    // The CE-126P: the FEED key; its paper the capability printer/paper-output
    // while it is plugged in; its cassette recorder.
    PeripheralDescriptor ce126p;
    ce126p.id = PeripheralId{kCe126p};
    ce126p.name = kCe126p;
    ce126p.fits = {PinOutId{kPort11PrinterPinOut}};
    ce126p.controls = Ce126p::controlDescriptors();
    ce126p.mediaPlaces = {MediaPlaceDescriptor{MediaPlaceId{calcu::media::kCassettePlace}, calcu::media::kCassetteKind,
                                               MediaPassage::Holding, {}}};
    ce126p.components = {ComponentDescriptor{ComponentId{"printer"}, "CE-126P printer", Depth::Functional, std::nullopt}};
    return {ce140f, hostDrive, ce126p};
}

} // namespace

const Catalogue& catalogue() {
    static const Catalogue c({pc1403h(), pc1403(), pc1401(), pc1402()}, peripherals());
    return c;
}

const Catalogue& harnessCatalogue() {
    static const Catalogue c({pc1403h(), pc1403(), pc1401(), pc1402(), pc1421()}, peripherals());
    return c;
}

BuildResult Builder1403::build(const BuildRequest& req, const Catalogue& cat) {
    BuildResult r;
    const MachineDescriptor* d = cat.model(req.model);
    if (!d) {
        r.refusal = "Unknown model " + req.model.value + ".";
        return r;
    }
    std::vector<std::span<const std::uint8_t>> images;
    for (const RomEntry& entry : d->romsFor(req.variant)) {
        if (const RomImage* image = imageOf(req, entry.fileName)) images.emplace_back(image->bytes);
        else r.missingRoms.push_back(entry.fileName);
    }
    if (!r.missingRoms.empty()) return r;
    std::unique_ptr<Pc140xMachine> machine;
    const std::string& model = d->model.value;
    if (model == kPc1401 || model == kPc1402) {
        // The PC-1401: 4 KB at 3800-47FF; the PC-1402: 10 KB at 2000-47FF.
        const bool large = model == kPc1402;
        auto board = std::make_unique<Board1401>(large ? Board1401::pc1402() : Board1401::pc1401(), req.soundRate);
        board->loadRoms(images[0], images[1]);
        // The key scan [ROM:pc1401/cpu-1401.rom@048F] and its RTN at 0505.
        machine = std::make_unique<Pc140xMachine>(
            *d, std::move(board), kPc1401Basic, /*inspector=*/true,
            Pc140xMachine::RomFacts{0x048F, 0x0505, large ? kTraceModelPc1402 : kTraceModelPc1401});
    } else if (model == kPc1421) {
        // 4 KB at 3800-47FF, as the PC-1401.
        auto board = std::make_unique<Board1401>(Board1401::pc1421(), req.soundRate);
        board->loadRoms(images[0], images[1]);
        // The key scan [ROM:pc1421/cpu-1421.rom@048F] and its RTN at 050B.
        machine = std::make_unique<Pc140xMachine>(*d, std::move(board), kPc1421Basic, /*inspector=*/false,
                                                  Pc140xMachine::RomFacts{0x048F, 0x050B, kTraceModelPc1421});
    } else {
        // The PC-1403H: 32 KB at 8000-FFFF; the PC-1403: 8 KB at E000-FFFF, with
        // images at 8000, A000 and C000.
        const bool small = model == kPc1403;
        const std::size_t ramBytes = small ? 0x2000 : 0x8000;
        auto board = std::make_unique<Board1403>(ramBytes, req.soundRate);
        board->loadRoms(images[0], {images[1], images[2], images[3], images[4]});
        // The key scan [ROM:pc1403/introm.bin@0E68] and its RTN at 0EC6.
        machine = std::make_unique<Pc140xMachine>(
            *d, std::move(board), ramBytes,
            Pc140xMachine::RomFacts{0x0E68, 0x0EC6, small ? kTraceModelPc1403 : kTraceModelPc1403H});
    }
    // The peripherals of the request (a preset's), plugged in at the build:
    // the build is the start, so nothing follows.
    for (const PeripheralRequest& p : req.peripherals)
        if (const ChangeResult c = machine->attach(p, cat); c.refused) {
            r.refusal = c.refused->reason;
            r.missingRoms = c.refused->missingRoms;
            return r;
        }
    r.machine = std::move(machine);
    return r;
}

} // namespace c1403
