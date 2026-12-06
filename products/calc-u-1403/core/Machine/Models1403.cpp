#include "Machine/Models1403.hpp"

#include "Board/Board1401.hpp"
#include "Board/Board1403.hpp"
#include "Machine/TraceRecords.hpp"

using calcu::machine::ContentUnit;
using calcu::machine::RomEncoding;
using calcu::machine::RomEntry;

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

constexpr std::uint32_t kPc1401CyclesPerSecond = 192'000;   // 576 kHz / 3
constexpr std::uint32_t kPc1421CyclesPerSecond = 256'000;   // 768 kHz / 3 (unverified)

} // namespace

// Each generation's models differ in their RAM, which the ROM probes at cold
// start: the PC-1403H 32 KB at 8000-FFFF, the PC-1403 8 KB at E000-FFFF
// (with images at 8000, A000 and C000); the PC-1401 4 KB at 3800-47FF, the
// PC-1402 10 KB at 2000-47FF. The PC-1421 is a PC-1401 with its own CPU,
// ROMs, keys, symbols and clock; its variables sit lower than the PC-1401's,
// which the INSPECTOR's views do not know yet. Key scans:
// [ROM:pc1403/introm.bin@0E68] (RTN 0EC6), [ROM:pc1401/cpu-1401.rom@048F]
// (RTN 0505), [ROM:pc1421/cpu-1421.rom@048F] (RTN 050B).
const std::vector<Model1403>& models() {
    using B = Model1403::Board;
    static const std::vector<Model1403> m = {
        {kPc1403H, "SC61860A31", B::B, Board1403::kCyclesPerSecond, &Sc61860Keyboard::pc1403(), &Sc61860Lcd::pc1403(),
         &kPc1403Roms, 0x8000, 0x10000, &kPc1403SystemRam, &kPc1403Basic, 0x0E68, 0x0EC6, kTraceModelPc1403H, true,
         true},
        {kPc1403, "SC61860A31", B::B, Board1403::kCyclesPerSecond, &Sc61860Keyboard::pc1403(), &Sc61860Lcd::pc1403(),
         &kPc1403Roms, 0xE000, 0x10000, &kPc1403SystemRam, &kPc1403Basic, 0x0E68, 0x0EC6, kTraceModelPc1403, true,
         true},
        {kPc1401, "SC61860A08", B::Pc1401, kPc1401CyclesPerSecond, &Sc61860Keyboard::pc1401(), &Sc61860Lcd::pc1401(),
         &kPc1401Roms, 0x3800, Board1401::kRamEnd, &kPc1401SystemRam, &kPc1401Basic, 0x048F, 0x0505,
         kTraceModelPc1401, true, true},
        {kPc1402, "SC61860A08", B::Pc1401, kPc1401CyclesPerSecond, &Sc61860Keyboard::pc1401(), &Sc61860Lcd::pc1401(),
         &kPc1401Roms, 0x2000, Board1401::kRamEnd, &kPc1401SystemRam, &kPc1401Basic, 0x048F, 0x0505,
         kTraceModelPc1402, true, true},
        {kPc1421, "SC61860A12", B::Pc1401, kPc1421CyclesPerSecond, &Sc61860Keyboard::pc1421(), &Sc61860Lcd::pc1421(),
         &kPc1421Roms, 0x3800, Board1401::kRamEnd, &kPc1401SystemRam, &kPc1421Basic, 0x048F, 0x050B,
         kTraceModelPc1421, false, false},
    };
    return m;
}

const Model1403* modelOf(const std::string& id) {
    for (const Model1403& m : models())
        if (id == m.id) return &m;
    return nullptr;
}

std::unique_ptr<Sc61860Board> buildBoard(const Model1403& m, std::span<const std::span<const std::uint8_t>> roms,
                                         int soundRate) {
    if (m.board == Model1403::Board::B) {
        auto b = std::make_unique<Board1403>(m.ramEnd - m.ramStart, soundRate);
        b->loadRoms(roms[0], {roms[1], roms[2], roms[3], roms[4]});
        return b;
    }
    auto b = std::make_unique<Board1401>(m.ramStart, m.cyclesPerSecond, *m.keys, *m.panel, soundRate);
    b->loadRoms(roms[0], roms[1]);
    return b;
}

} // namespace c1403
