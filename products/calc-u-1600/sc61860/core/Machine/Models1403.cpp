#include "Machine/Models1403.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

#include "Board/BoardSpecs.hpp"
#include "Debug/Inspect/Inspector1261.hpp"
#include "Debug/Inspect/Inspector1350.hpp"
#include "Debug/Inspect/Inspector1401.hpp"
#include "Debug/Inspect/Inspector1403.hpp"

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

// The ROMs of the PC-1475: the SC61860A38's mask ROM and the eight 16 KB
// banks of its system ROM (PC-1403-ROM dumps/pc1475, PockEmul's images,
// checked on a real PC-1475).
const std::vector<VariantDescriptor> kPc1475Roms = {{{}, {
    {"PC1475-CPU.bin", RomEncoding::Binary, 0x2000, ContentUnit::Bytes, "a414496aac5ffb97100a790fd55cecff"},
    {"PC1475-BANK0.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "218c87934a8af4d102866179c53b3d9b"},
    {"PC1475-BANK1.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "ad6f07f3b06bae56f4d169ef4eb9d3e9"},
    {"PC1475-BANK2.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "55ab5f14df40121bf2defa386099e081"},
    {"PC1475-BANK3.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "03ef4275df220a7af3e3780e204b2dee"},
    {"PC1475-BANK4.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "81570f174e218851947935abb2cbfbfd"},
    {"PC1475-BANK5.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "92bfba56fc29f506ceaf6b867d4674c1"},
    {"PC1475-BANK6.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "9d7a60bed0e5a90a17b7510862ef6d73"},
    {"PC1475-BANK7.bin", RomEncoding::Binary, 0x4000, ContentUnit::Bytes, "4302504c030ed669879027018d2fb804"},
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
template <class Views>
std::unique_ptr<calcu::debugger::InspectorViews> inspector(const Board& board, const Model1403& m,
                                                           std::function<Port11Plugs()> plugs) {
    return std::make_unique<Views>(board, m, std::move(plugs));
}

// The Japanese models, each its export model's row but for these.
constexpr struct {
    const char *id, *exportModel;
    std::uint16_t traceModel;
} kJapanese[] = {{kPc1350J, kPc1350, 9}};

// The rows with each Japanese model after its export model.
std::vector<Model1403> withJapanese(std::vector<Model1403> rows) {
    for (const auto& j : kJapanese) {
        const auto of = std::find_if(rows.begin(), rows.end(),
                                     [&](const Model1403& m) { return std::string_view(m.id) == j.exportModel; });
        Model1403 m = *of;
        m.id = j.id;
        m.exportModel = j.exportModel;
        m.traceModel = j.traceModel;
        rows.insert(of + 1, m);
    }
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
// The PC-1475 is a PC-1360 with the PC-1403's keys and CAL mode and cards of
// up to 64 KB, of which 32 KB are memory; any key held at the cold start keeps
// the cards [ROM:pc1475/b3-1475.rom@4169].
// Key scans: [ROM:pc1403/introm.bin@0E68] (RTN 0EC6),
// [ROM:pc1401/cpu-1401.rom@048F] (RTN 0505), [ROM:pc1421/cpu-1421.rom@048F]
// (RTN 050B), [ROM:pc1360/cpu-1360.rom@00B5] (RTN 0116),
// [ROM:pc1261/cpu-1261.rom@03C1] (RTN 0424), [ROM:pc1460/introm.bin@0E68]
// (RTN 0EC6), [ROM:pc1350/cpu-1350.rom@0436] (RTN 0498),
// [ROM:pc1475/cpu-1475.rom@1B2D] (RTN 1B88): where the scan goes on behind its
// BRK test, since the questions at the start enter there.
const std::vector<Model1403>& models() {
    static const std::vector<Model1403> m = withJapanese({
        {.id = kPc1403H, .group = kPc1403, .traceModel = 0,
         .cpu = "SC61860A31", .board = &kPc1403Board, .cyclesPerSecond = kCyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1403(), .panel = &Sc61860Lcd::pc1403(), .roms = &kPc1403Roms,
         .ramStart = 0x8000, .ramEnd = 0x10000, .drives = true,
         .systemRam = &kPc1403SystemRam, .basic = &kPc1403Basic, .keyScan = 0x0E68, .keyScanReturn = 0x0EC6,
         .coldStartAnswer = "enter", .startupPreset = "examples:pc1403/startup/default-pc1403.pc1403",
         .font = &kPc140xFont, .passThrough = kPc1403FarCalls, .inspector = inspector<Inspector1403>},
        {.id = kPc1403, .group = kPc1403, .traceModel = 1,
         .cpu = "SC61860A31", .board = &kPc1403Board, .cyclesPerSecond = kCyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1403(), .panel = &Sc61860Lcd::pc1403(), .roms = &kPc1403Roms,
         .ramStart = 0xE000, .ramEnd = 0x10000, .drives = true,
         .systemRam = &kPc1403SystemRam, .basic = &kPc1403Basic, .keyScan = 0x0E68, .keyScanReturn = 0x0EC6,
         .coldStartAnswer = "enter",
         .font = &kPc140xFont, .passThrough = kPc1403FarCalls, .inspector = inspector<Inspector1403>},
        {.id = kPc1401, .group = kPc1401, .traceModel = 2,
         .cpu = "SC61860A08", .board = &kPc1401Board, .cyclesPerSecond = kPc1401CyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1401(), .panel = &Sc61860Lcd::pc1401(), .roms = &kPc1401Roms,
         .ramStart = 0x3800, .ramEnd = 0x4800,
         .systemRam = &kPc1401SystemRam, .basic = &kPc1401Basic, .keyScan = 0x048F, .keyScanReturn = 0x0505,
         .font = &kPc140xFont, .inspector = inspector<Inspector1401>},
        {.id = kPc1402, .group = kPc1401, .traceModel = 3,
         .cpu = "SC61860A08", .board = &kPc1401Board, .cyclesPerSecond = kPc1401CyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1401(), .panel = &Sc61860Lcd::pc1401(), .roms = &kPc1401Roms,
         .ramStart = 0x2000, .ramEnd = 0x4800,
         .systemRam = &kPc1401SystemRam, .basic = &kPc1401Basic, .keyScan = 0x048F, .keyScanReturn = 0x0505,
         .font = &kPc140xFont, .inspector = inspector<Inspector1401>},
        {.id = kPc1421, .group = kPc1421, .traceModel = 4,
         .cpu = "SC61860A12", .board = &kPc1401Board, .cyclesPerSecond = kPc1421CyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1421(), .panel = &Sc61860Lcd::pc1421(), .roms = &kPc1421Roms,
         .ramStart = 0x3800, .ramEnd = 0x4800,
         .systemRam = &kPc1401SystemRam, .basic = &kPc1421Basic, .keyScan = 0x048F, .keyScanReturn = 0x050B,
         .font = &kPc140xFont, .charKeys = kPc1421CharKeys, .inspector = inspector<Inspector1401>,
         .financial = true},
        {.id = kPc1360, .group = kPc1360, .traceModel = 5,
         .cpu = "SC61860A23", .board = &kPc1360Board, .cyclesPerSecond = kCyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1360(), .panel = &Sc61860Lcd::pc1360(), .roms = &kPc1360Roms,
         .ramStart = 0x8000, .ramEnd = 0x10000, .drives = true,
         .systemRam = &kPc1360SystemRam, .basic = &kPc1360Basic, .keyScan = 0x00B5, .keyScanReturn = 0x0116,
         .resetKey = "cls", .keyHeldAddress = 0x287C, .keyHeldMask = 0x01,   // [ROM:pc1360/cpu-1360.rom@017A]
         .coldStartAnswer = "y", .startupPreset = "examples:pc1360/startup/default-pc1360.pc1360",
         .font = &kPc1360Font, .charKeys = kPc1360CharKeys, .passThrough = kPc1360FarCalls},
        {.id = kPc1261, .group = kPc1261, .traceModel = 6,
         .cpu = "SC61860A11", .board = &kPc1261Board, .cyclesPerSecond = kCyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1261(), .panel = &Sc61860Lcd::pc1261(), .roms = &kPc1261Roms,
         .ramStart = 0x4000, .ramEnd = 0x6800,
         .systemRam = &kPc1261SystemRam, .basic = &kPc1261Basic, .keyScan = 0x03C1, .keyScanReturn = 0x0424,
         .keyHeldAddress = 0x662B, .keyHeldMask = 0x01,   // [ROM:pc1261/cpu-1261.rom@1195]
         .slideModeAddress = 0x203C,                      // [ROM:pc1261/cpu-1261.rom@18DA]
         .font = &kPc1261Font, .charKeys = kPc1261CharKeys, .inspector = inspector<Inspector1261>},
        {.id = kPc1460, .group = kPc1460, .traceModel = 7,
         .cpu = "SC61860A29", .board = &kPc1460Board, .cyclesPerSecond = kCyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1460(), .panel = &Sc61860Lcd::pc1403(), .roms = &kPc1460Roms,
         .ramStart = 0x8000, .ramEnd = 0x10000, .drives = true,
         .systemRam = &kPc1403SystemRam, .basic = &kPc1460Basic, .keyScan = 0x0E68, .keyScanReturn = 0x0EC6,
         .coldStartAnswer = "enter", .startupPreset = "examples:pc1460/startup/default-pc1460.pc1460",
         .font = &kPc140xFont, .passThrough = kPc1460FarCalls, .inspector = inspector<Inspector1403>},
        {.id = kPc1350, .group = kPc1350, .traceModel = 8,
         .cpu = "SC61860A13", .board = &kPc1350Board, .cyclesPerSecond = kCyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1350(), .panel = &Sc61860Lcd::pc1350(), .roms = &kPc1350Roms,
         .ramStart = 0x2000, .ramEnd = 0x7000, .ramBesideCards = 0x1000,
         .systemRam = &kPc1350SystemRam, .basic = &kPc1350Basic, .keyScan = 0x0436, .keyScanReturn = 0x0498,
         .resetKey = "cls", .keyHeldAddress = 0x6F11, .keyHeldMask = 0x01, .powerOffMark = 0x5A,
         .font = &kPc1350Font, .charKeys = kPc1360CharKeys, .inspector = inspector<Inspector1350>},
        {.id = kPc1475, .group = kPc1475, .traceModel = 10,
         .cpu = "SC61860A38", .board = &kPc1475Board, .cyclesPerSecond = kCyclesPerSecond,
         .keys = &Sc61860Keyboard::pc1475(), .panel = &Sc61860Lcd::pc1475(), .roms = &kPc1475Roms,
         .ramStart = 0x8000, .ramEnd = 0x10000, .drives = true,
         .systemRam = &kPc1360SystemRam, .basic = &kPc1475Basic, .keyScan = 0x1B2D, .keyScanReturn = 0x1B88,
         .keyHeldAddress = 0x2A7C, .keyHeldMask = 0x01,   // [ROM:pc1475/cpu-1475.rom@1592]
         .coldStartAnswer = "y", .startupPreset = "examples:pc1475/startup/default-pc1475.pc1475",
         .font = &kPc1475Font, .passThrough = kPc1475FarCalls},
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
    const std::uint32_t own = m.ownRam();
    return Board(*m.board, {m.cyclesPerSecond, *m.keys, *m.panel, m.ramEnd - own, own}, soundRate);
}

std::unique_ptr<Board> buildBoard(const Model1403& m, std::span<const std::span<const std::uint8_t>> roms,
                                  int soundRate) {
    std::unique_ptr<Board> b(new Board(makeBoard(m, soundRate)));
    b->loadRoms(roms);
    return b;
}

} // namespace c1403
