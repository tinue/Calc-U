#include "Machine/Models1403.hpp"

#include <type_traits>
#include <utility>

#include "Board/Board1350.hpp"
#include "Board/Board1360.hpp"
#include "Board/Board1403.hpp"
#include "Board/BoardSpecs.hpp"
#include "Debug/Inspect/Inspector1261.hpp"
#include "Debug/Inspect/Inspector1350.hpp"
#include "Debug/Inspect/Inspector1401.hpp"
#include "Debug/Inspect/Inspector1403.hpp"
#include "Machine/TraceRecords.hpp"

using calcu::machine::ContentUnit;
using calcu::machine::RomEncoding;
using calcu::machine::RomEntry;
using calcu::machine::VariantDescriptor;
using calcu::machine::VariantId;

namespace c1403 {

namespace {

// The ROMs of the PC-1403H and the PC-1403: the SC61860A31's mask ROM and the
// four 16 KB banks, latch 08-0B. Our own PC-1403H dump, byte-identical to the PC-1403's
// (PC-1403-ROM dumps/pc1403h; md5s as roms/fetch_roms.sh checks them).
const std::vector<VariantDescriptor> kPc1403Roms = {{{}, {
    {"PC1403-INTROM.bin", RomEncoding::Binary, 0x2000, ContentUnit::Bytes, "ebc6b1f075881394720d70aa72043c9b"},
    {"PC1403-BANK08.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "6d5a89e8c84af6db69266bee8ce7d66f"},
    {"PC1403-BANK09.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "a0f6db4f046ee08f1d2d98b60b6d0d79"},
    {"PC1403-BANK0A.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "c159568f047dfb8db9c7c3ce34dc6c79"},
    {"PC1403-BANK0B.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "2cdb5ac63c5acb01b57b750ad4a9bd25"},
}}};

// The ROMs of the PC-1401 and the PC-1402: the SC61860A08's mask ROM and the
// 32 KB BASIC ROM at 8000 (PC-1403-ROM dumps/pc1401, PockEmul's images,
// checked on a real PC-1401 and PC-1402).
const std::vector<VariantDescriptor> kPc1401Roms = {{{}, {
    {"PC1401-CPU.bin", RomEncoding::Binary, 0x2000, ContentUnit::Bytes, "7c90426e332cdd788b90eb9e34f51769"},
    {"PC1401-BASIC.bin", RomEncoding::Binary, 0x8000, ContentUnit::Bytes, "2ab81b0c528eac2edcb74ae1265b06e2"},
}}};

// The ROMs of the PC-1421: the SC61860A12's mask ROM and its 32 KB BASIC ROM
// at 8000 (PC-1403-ROM dumps/pc1421).
const std::vector<VariantDescriptor> kPc1421Roms = {{{}, {
    {"PC1421-CPU.bin", RomEncoding::Binary, 0x2000, ContentUnit::Bytes, "7e64deec6ce068a516cb88b6d883b19a"},
    {"PC1421-BASIC.bin", RomEncoding::Binary, 0x8000, ContentUnit::Bytes, "bc32962825e4fce882eeeefdf3d5bced"},
}}};

// The ROMs of the PC-1360: the SC61860A23's mask ROM and the eight 16 KB
// banks of its system ROM, version 5 (PC-1403-ROM dumps/pc1360, the images
// MAME has) and version 2 (dumps/pc1360v2), which has version 5's mask ROM
// and bank 6.
const std::vector<VariantDescriptor> kPc1360Roms = {
    {VariantId{"5"}, {
        {"PC1360-CPU.bin", RomEncoding::Binary, 0x2000, ContentUnit::Bytes, "8caabbf24b0a8c0e12eb3349c8193665"},
        {"PC1360-BANK0.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "4c7099e6aec584d3be6b147fd287e0e7"},
        {"PC1360-BANK1.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "8b6a1ec56520dda67fede66e00356540"},
        {"PC1360-BANK2.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "9c293dbdf541b968bc75526e3496ee57"},
        {"PC1360-BANK3.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "ef24af2d80fb762e125b3509d98e0ef8"},
        {"PC1360-BANK4.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "3dd575fe7348b52f8f917df7ad0e7075"},
        {"PC1360-BANK5.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "2747e76f396a5112bc7443bb3881d877"},
        {"PC1360-BANK6.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "c6e7a88e8f9851e43ddbff86fcd37f4c"},
        {"PC1360-BANK7.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "f77fc00bad6f519a7337ffadf4e193e7"},
    }},
    {VariantId{"2"}, {
        {"PC1360-CPU.bin", RomEncoding::Binary, 0x2000, ContentUnit::Bytes, "8caabbf24b0a8c0e12eb3349c8193665"},
        {"PC1360V2-BANK0.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "653d40e6e698a15b5e73c3f5f1b231fa"},
        {"PC1360V2-BANK1.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "ae1716c6da2316383afdcbe9936f5b91"},
        {"PC1360V2-BANK2.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "9d33e51c69975f92a6d9863cbc69712c"},
        {"PC1360V2-BANK3.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "4d0db274e775cd51119184f911c0f1bc"},
        {"PC1360V2-BANK4.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "2d8367f3af511abf57f8185fbf566f9b"},
        {"PC1360V2-BANK5.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "08391c2ebaa8b397b5920e11d9622e2e"},
        {"PC1360-BANK6.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "c6e7a88e8f9851e43ddbff86fcd37f4c"},
        {"PC1360V2-BANK7.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "31c9dd3b5f2bebd75aab95659f2f329f"},
    }},
};

// The ROMs of the PC-1261: the SC61860A11's mask ROM and its 32 KB BASIC ROM
// at 8000, validated on a real PC-1261 (PC-1403-ROM dumps/pc1261).
const std::vector<VariantDescriptor> kPc1261Roms = {{{}, {
    {"PC1261-CPU.bin", RomEncoding::Binary, 0x2000, ContentUnit::Bytes, "52d34db633c222fc5cd692c816f0b1c8"},
    {"PC1261-BASIC.bin", RomEncoding::Binary, 0x8000, ContentUnit::Bytes, "b540f44a543f2f37b1cec909b6ba8f4d"},
}}};

// The ROMs of the PC-1460: the SC61860A29's mask ROM and the four 16 KB
// banks, latch 00-03 (PC-1403-ROM dumps/pc1460).
const std::vector<VariantDescriptor> kPc1460Roms = {{{}, {
    {"PC1460-INTROM.bin", RomEncoding::Binary, 0x2000, ContentUnit::Bytes, "820e33cbbd84d2b0d97cdf1b1300ff79"},
    {"PC1460-BANK00.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "6da8f3efc6c5d30a97aac54839e92c3b"},
    {"PC1460-BANK01.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "56fe3ee2c96ec0b19038e15e4787cf91"},
    {"PC1460-BANK02.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "da8602a1f93aaf6b58d4ba0473a2c242"},
    {"PC1460-BANK03.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "2093aa1074b8469526be1f4f61fccdb3"},
}}};

// The ROMs of the PC-1350: the SC61860A13's mask ROM and its 32 KB BASIC ROM
// at 8000, version 1 (PC-1403-ROM dumps/pc1350, the images MAME has) and
// version 0 (dumps/pc1350v0), which has version 1's mask ROM.
const std::vector<VariantDescriptor> kPc1350Roms = {
    {VariantId{"1"}, {
        {"PC1350-CPU.bin", RomEncoding::Binary, 0x2000, ContentUnit::Bytes, "720d02aaf0c39aa36688b8b776a3f009"},
        {"PC1350-BASIC.bin", RomEncoding::Binary, 0x8000, ContentUnit::Bytes, "e437932e0c21245acc7d388dd2cbcf1e"},
    }},
    {VariantId{"0"}, {
        {"PC1350-CPU.bin", RomEncoding::Binary, 0x2000, ContentUnit::Bytes, "720d02aaf0c39aa36688b8b776a3f009"},
        {"PC1350V0-BASIC.bin", RomEncoding::Binary, 0x8000, ContentUnit::Bytes, "f2a908225a327ca7619eb91c04d1fe7a"},
    }},
};

constexpr std::uint32_t kPc1401CyclesPerSecond = 192'000;   // 576 kHz / 3
constexpr std::uint32_t kPc1421CyclesPerSecond = 256'000;   // 768 kHz / 3 (unverified)
constexpr std::uint32_t kCyclesPerSecond = 256'000;         // the other models': 768 kHz / 3

// The INSPECTOR views of a model.
template <class Views, class B = Board>
std::unique_ptr<calcu::debugger::InspectorViews> inspector(const Sc61860Board& board, const Model1403& m,
                                                           std::function<Port11Plugs()> plugs) {
    const B& b = static_cast<const B&>(board);
    if constexpr (std::is_same_v<Views, Inspector1401>)
        return std::make_unique<Views>(b, m.cpu, m.ramStart, *m.systemRam, m.financial, std::move(plugs));
    else if constexpr (std::is_same_v<Views, Inspector1403>)
        return std::make_unique<Views>(b, m.cpu, m.ramStart, *m.systemRam, std::move(plugs));
    else
        return std::make_unique<Views>(b, *m.systemRam, std::move(plugs));
}

// The rows and, after its export model the PC-1350 at their end, the PC-1350J.
std::vector<Model1403> withPc1350J(std::vector<Model1403> rows) {
    Model1403 m = rows.back();
    m.id = kPc1350J;
    m.traceModel = kTraceModelPc1350J;
    m.exportModel = kPc1350;
    rows.push_back(m);
    return rows;
}

} // namespace

// Each generation's models differ in their RAM, which the ROM probes at cold
// start: the PC-1403H 32 KB at 8000-FFFF, the PC-1403 8 KB at E000-FFFF
// (with images at 8000, A000 and C000); the PC-1401 4 KB at 3800-47FF, the
// PC-1402 10 KB at 2000-47FF. The PC-1421 is a PC-1401 with its own CPU,
// ROMs, keys, symbols and clock; its fixed variables sit lower than the PC-1401's,
// below the work cells of its financial functions. The PC-1360 has no RAM of its
// own: its RAM cards (Machine/RamCard) sit at the top of 8000-FFFF, its row's
// RAM the most two cards can fill; any key held at the cold start keeps the
// cards [ROM:pc1360/B3-1360.rom@4169].
// The PC-1261 has 10 KB at 4000-67FF. The PC-1460 is a PC-1403 with other
// banks and its RAM on a card, its clock the PC-1403's (unverified). The
// PC-1350 has 4 KB of its own at 6000-6FFF and a card below them: its row's
// RAM is that with the largest card. The POWER switch leaves 5A in (20), A5
// is its automatic power-off [ROM:pc1350/cpu-1350.rom@04BF]. The Japanese
// PC-1350, the PC-1350J, is the same machine without the export model's jumper.
// Key scans: [ROM:pc1403/introm.bin@0E68] (RTN 0EC6),
// [ROM:pc1401/cpu-1401.rom@048F] (RTN 0505), [ROM:pc1421/cpu-1421.rom@048F]
// (RTN 050B), [ROM:pc1360/cpu-1360.rom@00B5] (RTN 0116),
// [ROM:pc1261/cpu-1261.rom@03C1] (RTN 0424), [ROM:pc1460/introm.bin@0E68]
// (RTN 0EC6), [ROM:pc1350/cpu-1350.rom@0436] (RTN 0498).
const std::vector<Model1403>& models() {
    using B = Model1403::Class;
    static const std::vector<Model1403> m = withPc1350J({
        {.id = kPc1403H, .group = kPc1403, .traceModel = kTraceModelPc1403H,
         .cpu = "SC61860A31", .boardClass = B::B, .cyclesPerSecond = Board1403::kCyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1403(), .panel = &Sc61860Lcd::pc1403(), .roms = &kPc1403Roms, .firstBank = 0x08,
         .ramStart = 0x8000, .ramEnd = 0x10000, .drives = true,
         .systemRam = &kPc1403SystemRam, .basic = &kPc1403Basic, .keyScan = 0x0E68, .keyScanReturn = 0x0EC6,
         .coldStartAnswer = "enter", .startupPreset = "examples:pc1403/startup/default-pc1403.pc1403",
         .font = &kPc140xFont, .passThrough = kPc1403FarCalls, .inspector = inspector<Inspector1403, Board1403>},
        {.id = kPc1403, .group = kPc1403, .traceModel = kTraceModelPc1403,
         .cpu = "SC61860A31", .boardClass = B::B, .cyclesPerSecond = Board1403::kCyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1403(), .panel = &Sc61860Lcd::pc1403(), .roms = &kPc1403Roms, .firstBank = 0x08,
         .ramStart = 0xE000, .ramEnd = 0x10000, .drives = true,
         .systemRam = &kPc1403SystemRam, .basic = &kPc1403Basic, .keyScan = 0x0E68, .keyScanReturn = 0x0EC6,
         .coldStartAnswer = "enter",
         .font = &kPc140xFont, .passThrough = kPc1403FarCalls, .inspector = inspector<Inspector1403, Board1403>},
        {.id = kPc1401, .group = kPc1401, .traceModel = kTraceModelPc1401,
         .cpu = "SC61860A08", .board = &kPc1401Board, .cyclesPerSecond = kPc1401CyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1401(), .panel = &Sc61860Lcd::pc1401(), .roms = &kPc1401Roms,
         .ramStart = 0x3800, .ramEnd = 0x4800,
         .systemRam = &kPc1401SystemRam, .basic = &kPc1401Basic, .keyScan = 0x048F, .keyScanReturn = 0x0505,
         .font = &kPc140xFont, .inspector = inspector<Inspector1401>},
        {.id = kPc1402, .group = kPc1401, .traceModel = kTraceModelPc1402,
         .cpu = "SC61860A08", .board = &kPc1401Board, .cyclesPerSecond = kPc1401CyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1401(), .panel = &Sc61860Lcd::pc1401(), .roms = &kPc1401Roms,
         .ramStart = 0x2000, .ramEnd = 0x4800,
         .systemRam = &kPc1401SystemRam, .basic = &kPc1401Basic, .keyScan = 0x048F, .keyScanReturn = 0x0505,
         .font = &kPc140xFont, .inspector = inspector<Inspector1401>},
        {.id = kPc1421, .group = kPc1421, .traceModel = kTraceModelPc1421,
         .cpu = "SC61860A12", .board = &kPc1401Board, .cyclesPerSecond = kPc1421CyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1421(), .panel = &Sc61860Lcd::pc1421(), .roms = &kPc1421Roms,
         .ramStart = 0x3800, .ramEnd = 0x4800,
         .systemRam = &kPc1401SystemRam, .basic = &kPc1421Basic, .keyScan = 0x048F, .keyScanReturn = 0x050B,
         .font = &kPc140xFont, .charKeys = kPc1421CharKeys, .inspector = inspector<Inspector1401>,
         .financial = true},
        {.id = kPc1360, .group = kPc1360, .traceModel = kTraceModelPc1360,
         .cpu = "SC61860A23", .boardClass = B::Pc1360, .cyclesPerSecond = Board1360::kCyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1360(), .panel = &Sc61860Lcd::pc1360(), .roms = &kPc1360Roms,
         .ramStart = 0x8000, .ramEnd = 0x10000, .cardSlots = 2, .drives = true,
         .systemRam = &kPc1360SystemRam, .basic = &kPc1360Basic, .keyScan = 0x00B5, .keyScanReturn = 0x0116,
         .resetKey = "cls", .keyHeldAddress = 0x287C, .keyHeldMask = 0x01,   // [ROM:pc1360/cpu-1360.rom@017A]
         .coldStartAnswer = "y", .startupPreset = "examples:pc1360/startup/default-pc1360.pc1360",
         .font = &kPc1360Font, .charKeys = kPc1360CharKeys},
        {.id = kPc1261, .group = kPc1261, .traceModel = kTraceModelPc1261,
         .cpu = "SC61860A11", .board = &kPc1261Board, .cyclesPerSecond = kCyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1261(), .panel = &Sc61860Lcd::pc1261(), .roms = &kPc1261Roms,
         .ramStart = 0x4000, .ramEnd = 0x6800,
         .systemRam = &kPc1261SystemRam, .basic = &kPc1261Basic, .keyScan = 0x03C1, .keyScanReturn = 0x0424,
         .keyHeldAddress = 0x662B, .keyHeldMask = 0x01,   // [ROM:pc1261/cpu-1261.rom@1195]
         .slideModeAddress = 0x203C,                      // [ROM:pc1261/cpu-1261.rom@18DA]
         .font = &kPc1261Font, .charKeys = kPc1261CharKeys, .inspector = inspector<Inspector1261>},
        {.id = kPc1460, .group = kPc1460, .traceModel = kTraceModelPc1460,
         .cpu = "SC61860A29", .boardClass = B::B, .cyclesPerSecond = Board1403::kCyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1460(), .panel = &Sc61860Lcd::pc1403(), .roms = &kPc1460Roms,
         .ramStart = 0x8000, .ramEnd = 0x10000, .cardSlots = 1, .drives = true,
         .systemRam = &kPc1403SystemRam, .basic = &kPc1460Basic, .keyScan = 0x0E68, .keyScanReturn = 0x0EC6,
         .coldStartAnswer = "enter", .startupPreset = "examples:pc1460/startup/default-pc1460.pc1460",
         .font = &kPc140xFont, .passThrough = kPc1460FarCalls, .inspector = inspector<Inspector1403, Board1403>},
        {.id = kPc1350, .group = kPc1350, .traceModel = kTraceModelPc1350,
         .cpu = "SC61860A13", .boardClass = B::Pc1350, .cyclesPerSecond = Board1350::kCyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1350(), .panel = &Sc61860Lcd::pc1350(), .roms = &kPc1350Roms,
         .ramStart = Board1350::kCardStart, .ramEnd = Board1350::kRamEnd, .cardSlots = 1,
         .ownRam = Board1350::kRamEnd - Board1350::kRamStart, .cardPinOut = kRamCard1350PinOut,
         .systemRam = &kPc1350SystemRam, .basic = &kPc1350Basic, .keyScan = 0x0436, .keyScanReturn = 0x0498,
         .resetKey = "cls", .keyHeldAddress = 0x6F11, .keyHeldMask = 0x01, .powerOffMark = 0x5A,
         .font = &kPc1350Font, .charKeys = kPc1360CharKeys, .inspector = inspector<Inspector1350, Board1350>},
    });
    return m;
}

const Model1403* modelOf(const std::string& id) {
    for (const Model1403& m : models())
        if (id == m.id) return &m;
    return nullptr;
}

Board makeBoard(const Model1403& m, int soundRate) {
    // Its own RAM ends where the row's does; the cards' lies below it.
    const std::uint32_t own = m.cardSlots ? m.ownRam : m.ramEnd - m.ramStart;
    return Board(*m.board, {m.cyclesPerSecond, *m.keys, *m.panel, m.ramEnd - own, own}, soundRate);
}

std::unique_ptr<Sc61860Board> buildBoard(const Model1403& m, std::span<const std::span<const std::uint8_t>> roms,
                                         int soundRate) {
    if (m.boardClass == Model1403::Class::Pc1360) {
        auto b = std::make_unique<Board1360>(soundRate);
        b->loadRoms(roms[0], {roms[1], roms[2], roms[3], roms[4], roms[5], roms[6], roms[7], roms[8]});
        return b;
    }
    if (m.boardClass == Model1403::Class::B) {
        auto b = std::make_unique<Board1403>(m.cardSlots ? 0 : m.ramEnd - m.ramStart, soundRate, m.firstBank, *m.keys);
        b->loadRoms(roms[0], {roms[1], roms[2], roms[3], roms[4]});
        return b;
    }
    if (m.boardClass == Model1403::Class::Pc1350) {
        auto b = std::make_unique<Board1350>(soundRate);
        b->loadRoms(roms[0], roms[1]);
        return b;
    }
    std::unique_ptr<Board> b(new Board(makeBoard(m, soundRate)));
    b->loadRoms(roms);
    return b;
}

} // namespace c1403
