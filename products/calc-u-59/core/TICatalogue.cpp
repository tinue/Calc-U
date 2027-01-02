#include "TICatalogue.hpp"
#include "ModuleFile.hpp"
#include "PC100C.hpp"
#include "TIKeys.hpp"
#include "TIMachine.hpp"
#include "TIRomText.hpp"
#include <string>

using namespace calcu::machine;

namespace {

// Tick rates: the resonator period. TI-59 455 kHz,
// TI-58 384 kHz, ±1% ceramic resonators (TP0240 clock chip,
// http://www.datamath.org/Chips/TP0240.htm; the service manual names 455 kHz
// and allows the TI-58 a 384 kHz part, "the preferred part"). The TI-58C has
// no clock chip and no resonator: its clock comes from the oscillator built
// into a TMC0580 DSCOM (CD2400 or CD2401), set by external R/C parts
// (http://www.datamath.org/Chips/TMC0580.htm; docs/developer/Core-Architecture.md,
// "TI-58C clock"). Its rate varies by unit; 394 kHz here is one real TI-58C's
// clock, from its error blinks; the emulator matches that unit's instruction
// counts exactly, but its rate wanders ~0.8% between sessions and other units
// run at PHI 194.7-200 kHz. One instruction is 32 ticks (÷ 2 two-phase ÷ 16
// digit-serial), 128 in the ROM's IDLE state on the TI-59 and TI-58.
constexpr TickRate kTI59Rate = 455'000, kTI58Rate = 384'000, kTI58CRate = 394'000;

// The ROM files of roms/fetch_roms.sh: the three instruction
// chips in the order they are concatenated, then the two constant files.
std::vector<RomEntry> romEntries(bool ti58c) {
    auto text = [](const char* name, std::uint64_t amount, ContentUnit unit, const char* md5) {
        return RomEntry{name, RomEncoding::Text, amount, unit, md5};
    };
    if (ti58c)
        return {text("CD2400.txt", 2560, ContentUnit::Words, "638c4d0c8359e00cf1f600884f43b789"),
                text("CD2401.txt", 2560, ContentUnit::Words, "3b0ec122cd34b214477780fd405ffdd8"),
                text("TMC0573.txt", 1024, ContentUnit::Words, "6c0cb7db542f3b74a28613ff4ed14bce"),
                text("CD2400-CONST-K.txt", 32, ContentUnit::Rows, "dbaee54fe0f478c7659d17bff4b790d4"),
                text("CD2401-CONST-K.txt", 32, ContentUnit::Rows, "ac81d5b45c736a0f45c3835f0d977b87")};
    return {text("TMC0582.txt", 2560, ContentUnit::Words, "c1cb6d40e063aae1ba7b851b11b1c18a"),
            text("TMC0583.txt", 2560, ContentUnit::Words, "2341a8e484c31ff24a16e70c14c1b3a3"),
            text("TMC0571B.txt", 1024, ContentUnit::Words, "599050d2b1c1900e64b56c089338d32e"),
            text("TMC0582-CONST-K.txt", 32, ContentUnit::Rows, "bf4fb6005177ffdec8f8ceee7e7e16d6"),
            text("TMC0583-CONST-K.txt", 32, ContentUnit::Rows, "81724f14b2827410650f032ef352b1aa")};
}

MachineDescriptor descriptor(const char* model, TickRate rate, bool ti59, bool ti58c) {
    MachineDescriptor d;
    d.model = ModelId{model};
    d.family = kTIFamily;
    if (!ti58c) d.group = ModelGroupId{"ti-58-59"};   // one ROM; the TI-58C has its own
    d.roms = romEntries(ti58c);
    d.tickRate = rate;
    SegmentLayout layout;
    for (const char* s : {"A", "B", "C", "D", "E", "F", "G"}) layout.segments.push_back({s, false});
    layout.segments.push_back({"DP", true});
    d.display.geometry = SegmentGeometry{12, layout, true};
    d.display.indicators = {{"C", true}};
    d.hasSound = false;
    for (const auto& k : tiKeys()) {
        KeyDescriptor kd{KeyId{std::string(k.id)}, {}};
        for (auto s : k.otherSpellings) kd.otherSpellings.emplace_back(s);
        d.keys.push_back(std::move(kd));
    }
    // Functional pin-outs, one peripheral each; a change is followed by a
    // power cycle.
    d.connectors = {
        {ConnectorId{"module-slot"}, "8 contacts",
         {{PinOutId{"module-slot"}, PinOutLevel::Functional, Takes::One, AfterChange::PowerCycle}}},
        {ConnectorId{"printer-connector"}, "11 pads",
         {{PinOutId{"printer-connector"}, PinOutLevel::Functional, Takes::One, AfterChange::PowerCycle}}},
    };
    d.places = {{PlaceName{"slot-1"}, ConnectorId{"module-slot"}, PinOutId{"module-slot"}, 1},
                {PlaceName{"printer"}, ConnectorId{"printer-connector"}, PinOutId{"printer-connector"}, 1}};
    // Depth as the machine is built (docs/developer/Core-Architecture.md
    // § Component Overview). The module (with its address register) and the
    // printer are peripherals behind the two functional connectors, not part
    // of TMC0501; their components are in their descriptors.
    const ComponentId cpu{"TMC0501"};
    d.components = {
        {cpu, "TMC0501 processor", Depth::Separate, std::nullopt},
        {ComponentId{"SCOM"}, ti58c ? "CD2400/CD2401 SCOM registers" : "TMC0582/TMC0583 SCOM registers",
         Depth::Folded, cpu},
        {ComponentId{"ROM"}, "instruction ROM", Depth::Separate, std::nullopt},
        {ComponentId{"RAM"}, "data RAM", Depth::Separate, std::nullopt},
        {ComponentId{"module-slot"}, "module slot", Depth::Functional, std::nullopt},
        {ComponentId{"printer-connector"}, "printer connector", Depth::Functional, std::nullopt},
    };
    if (ti59) {
        d.components.push_back({ComponentId{"card-reader"}, "magnetic card reader", Depth::Folded, cpu});
        d.mediaPlaces = {{MediaPlaceId{"card-reader"}, "magnetic-card", MediaPassage::PassThrough, {0, 1}}};
    }
    d.debugTargets = {DebugTargetId{"TMC0501"}};
    return d;
}

// The PC-100C: fits the printer connector, the
// keys PRINT and ADV and the switch TRACE, no ROM. Its paper is the
// capability `printer/paper-output` while it is plugged in.
PeripheralDescriptor pc100c() {
    PeripheralDescriptor p;
    p.id = kPC100C;
    p.name = "PC-100C";
    p.fits = {PinOutId{"printer-connector"}};
    p.controls = PC100C::controlDescriptors();
    p.components = {{ComponentId{"PC-100C"}, "PC-100C print cradle", Depth::Functional, std::nullopt}};
    return p;
}

// A Solid State ROM module: fits the module slot,
// its ROM file `<ID>.rom.yaml`, named by its
// description.
PeripheralDescriptor module(const TIModuleInfo& m) {
    PeripheralDescriptor p;
    p.id = PeripheralId{m.id};
    p.name = m.name;
    p.roms = {RomEntry{std::string(m.id) + ".rom.yaml", RomEncoding::Text, kModuleRomMaxBytes, ContentUnit::Bytes, m.md5}};
    p.fits = {PinOutId{"module-slot"}};
    p.components = {{ComponentId{m.chip}, std::string(m.chip) + " module ROM", Depth::Functional, std::nullopt}};
    return p;
}

} // namespace

const std::vector<TIModuleInfo>& tiModules() {
    // The md5 values of the module files of TI-59-ROM modules/
    // (b62f39b), as roms/fetch_roms.sh fetches and checks them.
    static const std::vector<TIModuleInfo> m = {
        {"ML", "Master Library", "TMC0541", "95f86c0a575f8c3b55b653fb0103caae", 25},
        {"ST", "Applied Statistics", "TMC0542", "40af2b3a19920d5860bd69ff2fecbfb4", 22},
        {"RE", "Investment", "TMC0543", "bb5231366b44f311d836481719a638ff", 16},
        {"SY", "Surveying", "TMC0544", "0d7dc45ab7b9e4f6cba2d55450754b7c", 25},
        {"NG", "Marine Navigation", "TMC0545", "44d7732bac0e070052e2faa83b1d8382", 30},
        {"AV", "Aviation", "TMC0546", "4505c252b6b8fce5f2a13335177871c4", 23},
        {"LE", "Leisure Library", "TMC0547", "1073a215908b991af2889a6ee2e04f8e", 21},
        {"SA", "Securities Analysis", "TMC0548", "65bb99dbae85a6e2c926b7d811dfe0ab", 15},
        {"BD", "Business Decisions", "TMC0549", "c4ab49b635ace328788b9626b1b512f5", 11},
        {"MU", "Math/Utilities", "TMC0550", "6c36a8686adb2e711566a1cdcc79e432", 21},
        {"EE", "EE Library", "TMC0551", "3a0720da6ebe2a516629bbaf1e1e1f0a", 19},
        {"SE", "Structural Engineering", "TMC0553", "172ea615500553dc6fa03bec3e73b042", 7},
        {"AG", "Agriculture", "TMC0554", "4903315a721f4ff41e60b40abbaeb284", 16},
        {"RP", "RPN Simulator", "TMC0555", "990cbcfbc7e7ca85e1cbdf9a754dc849", 1},
    };
    return m;
}

bool isTIModule(std::string_view id) {
    for (const auto& m : tiModules())
        if (id == m.id) return true;
    return false;
}

const Catalogue& tiCatalogue() {
    static const Catalogue c = [] {
        std::vector<PeripheralDescriptor> peripherals{pc100c()};
        for (const auto& m : tiModules()) peripherals.push_back(module(m));
        return Catalogue({descriptor("TI-59", kTI59Rate, true, false), descriptor("TI-58", kTI58Rate, false, false),
                          descriptor("TI-58C", kTI58CRate, false, true)},
                         std::move(peripherals));
    }();
    return c;
}

BuildResult TIMachineBuilder::build(const BuildRequest& request, const Catalogue& catalogue) {
    const MachineDescriptor* d = catalogue.model(request.model);
    if (!d || d->family != kTIFamily) return {nullptr, {}, "not a TI-58/59 model: \"" + request.model.value + "\""};
    const MachineVariant v = request.model.value == "TI-59"  ? MachineVariant::TI59
                             : request.model.value == "TI-58" ? MachineVariant::TI58
                                                              : MachineVariant::TI58C;
    std::vector<std::string_view> roms, constants;
    for (const auto& e : d->romsFor(std::nullopt))
        for (const auto& image : request.roms)
            if (image.fileName == e.fileName) {
                std::string_view text(reinterpret_cast<const char*>(image.bytes.data()), image.bytes.size());
                (e.unit == ContentUnit::Rows ? constants : roms).push_back(text);
            }
    std::string error;
    TIRoms decoded = decodeRomSet(v, roms, constants, error);
    if (!error.empty()) return {nullptr, {}, error};
    auto content = std::dynamic_pointer_cast<const TIConstantMemory>(request.content);
    auto machine = std::make_unique<TIMachine>(*d, v, decoded, v == MachineVariant::TI58C ? content : nullptr);
    // The peripherals of the request, attached at the build: the build is the
    // start, so no power cycle follows.
    for (const auto& p : request.peripherals)
        if (auto r = machine->attach(p, catalogue); r.refused) return {nullptr, {}, r.refused->reason};
    return {std::move(machine), {}, {}};
}
