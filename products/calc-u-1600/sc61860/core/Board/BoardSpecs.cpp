#include "Board/BoardSpecs.hpp"

namespace c1403 {

namespace {

using Region = BoardSpec::Region;
using Kind = Region::Kind;
using Register = BoardSpec::Register;
using Strobe = BoardSpec::Strobe::Kind;

// ── PC-1401, PC-1402, PC-1421 ──
// Around the SC61860A08, the PC-1421 around its SC61860A12: no gate array, no
// ROM banks. Address decoding (PC-1403-Ref PC-140x/PC-1401-Memory-Map.md):
constexpr Region kPc1401Regions[] = {
    // RAM from the model's base to 47FF: 3800 (PC-1401 and PC-1421, 4 KB),
    // 2000 (PC-1402, 10 KB). Everything else reads as open bus (unverified),
    // which the ROM's RAM probe at cold start takes for no RAM.
    {.from = 0x2000, .to = 0x4800, .kind = Kind::Ram},
    // Display RAM 6000-60BF, with images over the rest (7000: Gindhart; the
    // decoding is unverified).
    {.from = 0x6000, .to = 0x8000, .kind = Kind::Lcd, .tailWritable = true},
    {.from = 0x8000, .to = 0x10000, .kind = Kind::Rom},   // the BASIC ROM (SC613256)
};
// IB1 also reads high while the POWER switch is at OFF (the ROM reads it with
// every strobe off, cpu-1401.rom 05CA).
std::uint8_t pc1401Power(std::uint8_t, const Sc61860Keyboard& k) { return k.powerSwitchOff() ? 0x01 : 0x00; }

// ── PC-1261 ──
// Around its SC61860A11: no gate array, no ROM banks. The CPU's own address
// decoding (PC-1403-Ref PC-125x-126x/PC-1260-Memory-Map.md):
constexpr Region kPc1261Regions[] = {
    // Display RAM 1 at 2000-20BF, 2 at 2800-28BF, each with images at every 256
    // bytes of its block (the decoding within the block is unverified);
    // 3000-3FFF images of both (A12 is not decoded). The ROM keeps its stacks
    // and system cells in the display RAM's bytes that show no dots.
    {.from = 0x2000, .to = 0x4000, .kind = Kind::Lcd, .driverBlock = 0x800, .drivers = 2},
    {.from = 0x4000, .to = 0x6800, .kind = Kind::Ram},
    {.from = 0x8000, .to = 0x10000, .kind = Kind::Rom},
};
// IB4 also reads high where the slide switch or the export model's strap joins
// it with a driven line.
std::uint8_t pc1261Slide(std::uint8_t ib, const Sc61860Keyboard& k) {
    constexpr std::uint8_t kStrapIb3 = 0x04, kIb4 = 0x08;
    return (ib & (kStrapIb3 | k.slideJoins())) ? kIb4 : 0x00;
}

// ── PC-1350 ──
// Around its SC61860A13: a gate array that decodes A9-A15, no ROM banks.
// Address decoding (PC-1403-Ref PC-1350-1360/PC-1350-Memory-Map.md):
constexpr Region kPc1350Regions[] = {
    {.from = 0x2000, .to = 0x6000, .kind = Kind::Cards},
    {.from = 0x6000, .to = 0x7000, .kind = Kind::Ram},   // the machine's own, with the ROM's system cells
    // The five LCD drivers, 192 bytes each at the start of their 512-byte
    // block, again 256 bytes higher.
    {.from = 0x7000, .to = 0x7A00, .kind = Kind::Lcd, .driverBlock = 0x200, .drivers = 5},
    // The key strobe: b0-b6 KO1-KO7. KO7 reads the link of the export model
    // (Sc61860Keyboard).
    {.from = 0x7E00, .to = 0x8000, .kind = Kind::Register, .reg = Register::Strobe},
    // Not here: the program module and the extension ROM that FO b0 and 77FF b7
    // put at 8000. The ROM looks for the module at each start
    // [ROM:pc1350/bas-1350.rom@8816] and finds the BASIC ROM, which takes no
    // write.
    {.from = 0x8000, .to = 0x10000, .kind = Kind::Rom},
};

// ── PC-1403, PC-1403H, PC-1460 ──
// Around the SC61860A31, the PC-1460 around its SC61860A29, with a gate array
// that decodes A9-A15. Address decoding (PC-1403-Ref
// PC-140x/PC-1403-Memory-Map.md):
constexpr Region kPc1403Lcd{.from = 0x3000, .to = 0x3200, .kind = Kind::Lcd, .tailWritable = true};
// The EXT latch: the 11-pin data lines (read-back unverified).
constexpr Region kPc1403Ext{.from = 0x3A00, .to = 0x3C00, .kind = Kind::Register, .reg = Register::DataLines, .bits = 0x0F,
                            .readable = true};
// The ROM bank latch; read: low nibble the bank, b7 ACK.
constexpr Region kPc1403Bank{.from = 0x3C00, .to = 0x3E00, .kind = Kind::Register, .reg = Register::Bank, .bits = 0x0F,
                             .readable = true};
// The key strobes KO1-KO7 (D0-D6), OUT5 (D7), which IA8 reads back.
constexpr Region kPc1403Key{.from = 0x3E00, .to = 0x4000, .kind = Kind::Register, .reg = Register::Strobe, .readable = true};
constexpr Region kBankWindow{.from = 0x4000, .to = 0x8000, .kind = Kind::Bank};   // only the latch's low bits count
constexpr Region kPc1403Regions[] = {
    kPc1403Lcd, kPc1403Ext, kPc1403Bank, kPc1403Key, kBankWindow,
    // 32 KB (PC-1403H), or 8 KB at E000 with images (PC-1403).
    {.from = 0x8000, .to = 0x10000, .kind = Kind::Ram, .images = true},
};
// The PC-1460 (PC-1403-Ref PC-14x5-1475/PC-1460-ROM.md) has its RAM on its
// card; its 15-pin serial port has no peer, so its lines idle.
constexpr Region kPc1460Regions[] = {
    kPc1403Lcd, kPc1403Ext, kPc1403Bank, kPc1403Key, kBankWindow,
    {.from = 0x8000, .to = 0x10000, .kind = Kind::Cards},
};
// OUT5 is wired to IA8, as on every PC-1403 sold: the ROM drives OUT5 at
// each start and sets FF16 b7 (Japanese printer mode) when IA8 does not
// follow (PC-1403-Ref PC-140x-System-RAM.md, FF16).
constexpr BoardSpec::Strobe kPc1403Strobe{Strobe::Lines, 0x7F, 0x80};
// The 11-pin port (Port11.hpp): BUSY is FO b2, ACK 3C00 b7, and IB b4-b7 read
// the data pins: what the EXT latch drives or a device pulls high.
constexpr BoardSpec::PortIb kPc1403PortIb{.latched = 0xFF, .ack = 0, .pins = 0x0F, .shift = 4};

// ── PC-1360 ──
// Around its SC61860A23 and the gate array LZ92K34, which decodes A9-A15, so
// each register fills a 512-byte block. Address decoding (PC-1403-Ref
// PC-1350-1360/PC-1360-Memory-Map.md). The registers are write-only, four bits
// wide (data inputs D0-D3); a read of one gives the open bus.
constexpr Region kPc1360Bank{.from = 0x3400, .to = 0x3600, .kind = Kind::Register, .reg = Register::Bank, .bits = 0x07};   // BANK R
// PORT U: PO5 the 11-pin BUSY (b0), PO6-PO8 the serial ER, RR, RS.
constexpr Region kPc1360PortU{.from = 0x3800, .to = 0x3A00, .kind = Kind::Register, .reg = Register::Busy, .bits = 0x0F};
// PORT L: PO1-PO4 the 11-pin IO1, IO2, DOUT, DIN.
constexpr Region kPc1360PortL{.from = 0x3A00, .to = 0x3C00, .kind = Kind::Register, .reg = Register::DataLines, .bits = 0x0F};
constexpr Region kPc1360Slot{.from = 0x3C00, .to = 0x3E00, .kind = Kind::Register, .reg = Register::Slot, .bits = 0x0F};   // SLOT (RamCards)
// KEY: the key strobe, binary: 1-8 drives KS1-KS8, 0F all. KS8 reads the
// model jumper (Sc61860Keyboard): this is the export PC-1360.
constexpr Region kPc1360Key{.from = 0x3E00, .to = 0x4000, .kind = Kind::Register, .reg = Register::Strobe, .bits = 0x0F};
constexpr Region kPc1360Regions[] = {
    // The five LCD drivers, 192 bytes each at the start of their block, again
    // 256 bytes higher: display and system RAM.
    {.from = 0x2800, .to = 0x3200, .kind = Kind::Lcd, .driverBlock = 0x200, .drivers = 5},
    kPc1360Bank,
    {.from = 0x3600, .to = 0x3800, .kind = Kind::Register},   // BANK D: the PC-1360K's kanji-ROM page; nothing here
    kPc1360PortU, kPc1360PortL, kPc1360Slot, kPc1360Key, kBankWindow,
    {.from = 0x8000, .to = 0x10000, .kind = Kind::Cards},
};

// ── PC-1475 ──
// The PC-1360's registers around its SC61860A38 and the gate array LZ92K38;
// what differs (PC-1403-Ref PC-14x5-1475/PC-1475-Memory-Map.md):
constexpr Region kPc1475Regions[] = {
    // The two LCD drivers, 192 bytes each at the start of their block, again
    // 256 bytes higher: display and system RAM.
    {.from = 0x2800, .to = 0x2C00, .kind = Kind::Lcd, .driverBlock = 0x200, .drivers = 2},
    {.from = 0x2E00, .to = 0x3000, .kind = Kind::Register},   // the gate array's switch between PC-1475 and PC-1280
    // The low-battery latch, b0 and b1 set below the level: never here. The
    // open bus would switch the machine off [ROM:pc1475/cpu-1475.rom@1BC4].
    {.from = 0x3000, .to = 0x3200, .kind = Kind::Register, .bits = 0x00, .readable = true},
    {.from = 0x3200, .to = 0x3400, .kind = Kind::Register},   // which level the latch compares with
    kPc1360Bank,
    {.from = 0x3600, .to = 0x3800, .kind = Kind::Register, .reg = Register::CardPage, .bits = 0x03},
    // KS8 finds nothing on the export model; on the Japanese one it reads IA8.
    kPc1360PortU, kPc1360PortL, kPc1360Slot, kPc1360Key, kBankWindow,
    {.from = 0x8000, .to = 0x10000, .kind = Kind::Cards},
};

// Port IB with ACK at b6 and DIN at b7, b0-b5 as latched.
constexpr BoardSpec::PortIb portIb(std::uint8_t (*more)(std::uint8_t, const Sc61860Keyboard&) = nullptr, bool selects = false) {
    return {.latched = 0x3F, .ack = 0x40, .pins = kDin, .shift = 4, .more = more, .selects = selects};
}

} // namespace

// The keyboard's phase-2 strobes are IB1-IB6. The 11-pin port (PC-1403-Ref
// Shared/11-Pin-Port.md, after Kainka): BUSY FO b0, DOUT FO b1, ACK IB b6, DIN
// IB b7; it has no IO1 and IO2.
constinit const BoardSpec kPc1401Board{
    .regions = kPc1401Regions,
    .strobe = {Strobe::PortIb, 0x3F},
    .portIb = portIb(pc1401Power),
    .portF = {.busy = 0x01, .dout = 0x02, .cardBank = 0},
};

// The keyboard's phase-2 strobes are IB1-IB3; IB4 and the slide switch:
// Sc61860Keyboard. The 11-pin port (PC-1403-Ref Shared/11-Pin-Port.md): BUSY
// FO b0, DOUT FO b1, SEL1 IB b4 (IO1 of the later computers), SEL2 IB b5
// (IO2), ACK IB b6, DIN IB b7; ACK and DIN as its ROM reads them
// [ROM:pc1261/bas-1261.rom@A282]. It selects with SEL1 and SEL2
// (Port11/SelWire), not with a code on XOUT.
constinit const BoardSpec kPc1261Board{
    .regions = kPc1261Regions,
    .strobe = {Strobe::PortIb, 0x0F},
    .portIb = portIb(pc1261Slide, true),
    .portF = {.busy = 0x01, .dout = 0x02, .cardBank = 0},
};

// The 11-pin port as the ROM drives it: BUSY FO b2, DOUT FO b1, ACK IB b6,
// DIN IB b7 [ROM:pc1350/bas-1350.rom@A3E8]; no IO1 and IO2. The 15-pin serial
// port (IB b0-b5, FO b3) has no peer: its lines read as latched.
// The cold cell is the angle unit, DEGREE, in the display RAM: the ROM sets it
// only when it starts from scratch, not when a new machine starts with its
// card's memory.
constinit const BoardSpec kPc1350Board{
    .regions = kPc1350Regions,
    .strobe = {Strobe::Lines},
    .portIb = portIb(),
    .portF = {.busy = 0x04, .dout = 0x02, .cardBank = 0},
    .cards = RamCards::Layout::BelowRam,
    .coldCell = 0x787C,
    .coldValue = 0x01,
};

constinit const BoardSpec kPc1403Board{
    .regions = kPc1403Regions,
    .strobe = kPc1403Strobe,
    .portIb = kPc1403PortIb,
    .portF = {.busy = 0x04, .dout = 0, .cardBank = 0},
    .banks = 4,
    .firstBank = 0x08,
};

constinit const BoardSpec kPc1460Board{
    .regions = kPc1460Regions,
    .strobe = kPc1403Strobe,
    .portIb = kPc1403PortIb,
    .portF = {.busy = 0x04, .dout = 0, .cardBank = 0},
    .banks = 4,
    .firstBank = 0x00,
    .cards = RamCards::Layout::Top,
};

// The 11-pin port (11-Pin-Port.md, PC-1360 column): BUSY PORT U b0, the data
// lines PORT L b0-b3, read back with the devices' on IB b0-b3, ACK IB b4;
// b5-b7, the serial port's RD, CS and CD, read as latched. FO b2 selects the
// card's RAM bank.
constexpr BoardSpec::PortIb kPc1360PortIb{.latched = 0xE0, .ack = 0x10, .pins = 0x0F, .shift = 0};
constexpr BoardSpec::PortF kPc1360PortF{.busy = 0, .dout = 0, .cardBank = 0x04};

constinit const BoardSpec kPc1360Board{
    .regions = kPc1360Regions,
    .strobe = {Strobe::Number},
    .portIb = kPc1360PortIb,
    .portF = kPc1360PortF,
    .banks = 8,
    .cards = RamCards::Layout::Pair,
};

constinit const BoardSpec kPc1475Board{
    .regions = kPc1475Regions,
    .strobe = {Strobe::Number},
    .portIb = kPc1360PortIb,
    .portF = kPc1360PortF,
    .banks = 8,
    .cards = RamCards::Layout::PagedPair,
};

} // namespace c1403
