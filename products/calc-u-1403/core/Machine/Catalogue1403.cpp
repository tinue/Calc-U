#include "Machine/Catalogue1403.hpp"

#include "Board1403/Board1403.hpp"
#include "Ce126p/Ce126p.hpp"
#include "Machine/Pc1403Machine.hpp"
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

// The two differ only in their RAM; the ROM probes it at cold start.
MachineDescriptor descriptorOf(const char* model) {
    MachineDescriptor d;
    d.model = ModelId{model};
    d.family = ModelFamilyId{"PC-140x"};
    d.roms = kPc1403Roms;
    d.tickRate = Board1403::kCyclesPerSecond;
    d.display = Lcd1403::descriptor();
    d.hasSound = true;   // the buzzer (Board1403/Buzzer1403)
    for (const std::string& name : Keyboard1403::names()) d.keys.push_back(KeyDescriptor{KeyId{name}, {}});
    d.components = {ComponentDescriptor{ComponentId{"cpu"}, "SC61860A31", Depth::Separate, std::nullopt},
                    ComponentDescriptor{ComponentId{"keyboard"}, "key matrix and POWER switch", Depth::Functional,
                                        std::nullopt}};
    d.debugTargets = {DebugTargetId{"SC61860"}};   // Debug/Sc61860Debugging
    d.controls = Pc1403Machine::controls();
    d.connectors = {ConnectorDescriptor{ConnectorId{kPort11}, "11-pin port",
                                        {PinOutDescriptor{PinOutId{kPort11PinOut}, PinOutLevel::Functional,
                                                          Takes::Chain, AfterChange::Nothing},
                                         PinOutDescriptor{PinOutId{kPort11HostDrivePinOut}, PinOutLevel::Functional,
                                                          Takes::Chain, AfterChange::Nothing},
                                         PinOutDescriptor{PinOutId{kPort11PrinterPinOut}, PinOutLevel::Functional,
                                                          Takes::Chain, AfterChange::Nothing}}}};
    d.places = {PlaceDescriptor{PlaceName{kDiskDrivePlace}, ConnectorId{kPort11}, PinOutId{kPort11PinOut}, 1},
                PlaceDescriptor{PlaceName{calcu::media::kHostDrivePlace}, ConnectorId{kPort11}, PinOutId{kPort11HostDrivePinOut}, 1},
                PlaceDescriptor{PlaceName{kPrinterPlace}, ConnectorId{kPort11}, PinOutId{kPort11PrinterPinOut}, 1}};
    return d;
}

MachineDescriptor pc1403h() { return descriptorOf(kPc1403H); }
MachineDescriptor pc1403() { return descriptorOf(kPc1403); }

const RomImage* imageOf(const BuildRequest& req, const std::string& name) {
    for (const RomImage& i : req.roms)
        if (i.fileName == name) return &i;
    return nullptr;
}

} // namespace

const Catalogue& catalogue() {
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
    static const Catalogue c({pc1403h(), pc1403()}, {ce140f, hostDrive, ce126p});
    return c;
}

BuildResult Builder1403::build(const BuildRequest& req, const Catalogue& cat) {
    BuildResult r;
    const MachineDescriptor* d = cat.model(req.model);
    if (!d) {
        r.refusal = "Unknown model " + req.model.value + ".";
        return r;
    }
    std::array<const std::vector<std::uint8_t>*, 5> images{};
    const auto& entries = d->romsFor(req.variant);
    for (std::size_t i = 0; i < images.size() && i < entries.size(); ++i) {
        const RomImage* image = imageOf(req, entries[i].fileName);
        if (!image) {
            r.missingRoms.push_back(entries[i].fileName);
            continue;
        }
        images[i] = &image->bytes;
    }
    if (!r.missingRoms.empty()) return r;
    // The PC-1403H: 32 KB at 8000-FFFF; the PC-1403: 8 KB at E000-FFFF, with
    // images at 8000, A000 and C000.
    const bool small = d->model.value == kPc1403;
    auto machine = std::make_unique<Pc1403Machine>(*d, small ? 0x2000 : 0x8000,
                                                   small ? kTraceModelPc1403 : kTraceModelPc1403H, images, req.soundRate);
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
