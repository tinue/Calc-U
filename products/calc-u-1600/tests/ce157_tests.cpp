// The CE-157 kana module: 4 KB of RAM and a 4 KB ROM in one module, two
// regions of different kinds. Run against its definition from the ROM set of
// roms/ (`CE-157.module.yaml`, fetched from PC-1500-ROM).

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "../core/PC1500/PC1500Machine.hpp"
#include "SharpTestSupport.hpp"
#include "TestCards.hpp"
#include "TestHarness.hpp"
#include "TestRoms.hpp"
#include "formats/Md5.hpp"

using namespace calcu::machine;
using namespace sharptest;

namespace {

constexpr const char* kNoSet = "no ROM set in roms/";
// PRINT CHR$ 177, on the key E of the Japanese models: a katakana A.
const std::vector<int> kKanaA = {0x01, 0x41, 0x3D, 0x09, 0x07};
constexpr std::size_t kRamSize = 0x1000, kRomSize = 0x1000;

PinState pins(uint16_t addr, std::initializer_list<int> high) {
    PinState p;
    p.address = addr;
    for (int i : high) p.pin[i] = true;
    return p;
}

// The five columns of the character cell `cell` on the display, bit 0 on top.
std::vector<int> glyph(PC1500Machine& m, int cell) {
    const PC1500Display d = m.display();
    std::vector<int> out;
    for (int col = 0; col < 5; ++col) {
        int bits = 0;
        for (int row = 0; row < 7; ++row) bits |= int(d.pixel(cell * 6 + col, row)) << row;
        out.push_back(bits);
    }
    return out;
}

TEST(ce157_is_ram_and_rom) {
    SKIP_UNLESS(testRomSet() != nullptr, kNoSet);
    auto card = romSetCard("CE-157", CardHost::PC1500);
    CHECK(card != nullptr);
    if (!card) return;
    CHECK(!card->definition().isRom());
    CHECK(!card->definition().battery);
    const auto memories = card->debugMemories();
    CHECK_EQ(memories.size(), std::size_t{2});
    CHECK(memories[0].kind == CardMemory::Kind::Ram && memories[0].size == kRamSize);
    CHECK(memories[1].kind == CardMemory::Kind::Rom && memories[1].size == kRomSize);
    const auto image = card->debugImage();
    CHECK_EQ(image.size(), kRamSize + kRomSize);
    CHECK_EQ(calcu::formats::md5Hex(std::vector<std::uint8_t>(image.begin() + kRamSize, image.end())),
             std::string("785c42ec004646149195b64f753de429"));
}

TEST(ce157_hosts) {
    SKIP_UNLESS(testRomSet() != nullptr, kNoSet);
    CHECK(romSetCard("CE-157", CardHost::PC1500) != nullptr);
    CHECK(romSetCard("CE-157", CardHost::PC1500A) != nullptr);
    CHECK(romSetCard("CE-157", CardHost::PC1600Slot1) == nullptr);
    CHECK(romSetCard("CE-157", CardHost::PC1600Slot2) == nullptr);
}

TEST(ce157_pins) {
    SKIP_UNLESS(testRomSet() != nullptr, kNoSet);
    auto owned = romSetCard("CE-157", CardHost::PC1500);
    CHECK(owned != nullptr);
    if (!owned) return;
    SoftwareDefinedCard& card = *owned;
    uint8_t v = 0;
    // The RAM: S1 (pin 16) and S2 (pin 17), a 2 KB chip each.
    CHECK(card.respondsToWrite(pins(0x4800, {16}), 0x11).stored);
    CHECK(card.respondsToWrite(pins(0x57FF, {17}), 0x22).stored);
    CHECK(card.respondsToRead(pins(0x4800, {16}), v) && v == 0x11);
    CHECK(card.respondsToRead(pins(0x57FF, {17}), v) && v == 0x22);
    CHECK(!card.respondsToRead(pins(0x5800, {18}), v));
    CHECK(!card.respondsToRead(pins(0x3800, {4}), v));
    // The ROM: Y2 (pin 19) with PV (pin 3) low, 4 KB. PU (pin 2) is not decoded.
    CHECK(card.respondsToRead(pins(0x8000, {19}), v) && v == 0x55);
    CHECK(card.respondsToRead(pins(0x8000, {19, 2}), v) && v == 0x55);
    CHECK(card.respondsToRead(pins(0x8FFF, {19}), v) && v == 0xFF);
    CHECK(!card.respondsToRead(pins(0x8000, {19, 3}), v));
    CHECK(!card.respondsToRead(pins(0x9000, {19}), v));
    CHECK(!card.respondsToRead(pins(0xA000, {19}), v));
    // Neither the CPU nor a host poke writes it.
    PinState poke = pins(0x8000, {19});
    poke.direct = true;
    for (const PinState& p : {pins(0x8000, {19}), poke}) {
        const WriteResult w = card.respondsToWrite(p, 0x00);
        CHECK(w.claimed && !w.stored);
    }
    CHECK(card.respondsToRead(pins(0x8000, {19}), v) && v == 0x55);
}

// The RAM follows the built-in RAM on both models; a power loss empties it
// and leaves the ROM.
TEST(ce157_in_the_machines) {
    SKIP_UNLESS(testRomSet() != nullptr, kNoSet);
    struct Case { PC1500Variant model; CardHost host; uint16_t from; };
    for (const Case k : {Case{PC1500Variant::PC1500, CardHost::PC1500, 0x4800},
                         Case{PC1500Variant::PC1500A, CardHost::PC1500A, 0x5800}}) {
        PC1500Machine m(k.model);
        auto owned = romSetCard("CE-157", k.host);
        CHECK(owned != nullptr);
        if (!owned) return;
        SoftwareDefinedCard* card = owned.get();
        m.attachExpansionCard(std::move(owned));
        const uint16_t last = uint16_t(k.from + kRamSize - 1);
        m.memory().writeME0(k.from, 0x77);
        m.memory().writeME0(last, 0x78);
        CHECK(m.memory().readME0(k.from) == 0x77 && m.memory().readME0(last) == 0x78);
        m.memory().writeME0(uint16_t(last + 1), 0x44);
        CHECK(m.memory().readME0(uint16_t(last + 1)) != 0x44);
        card->powerLoss();
        CHECK(m.memory().readME0(k.from) == 0x00 && m.memory().readME0(last) == 0x00);
        CHECK(m.memory().readME0(0x8000) == 0x55);
    }
}

// The module's power-on code tells the system ROM of its character set
// (KATAFLAGS 785D, KATACHAR 785E), and CHR$ 177 shows a katakana A.
TEST(ce157_shows_kana) {
    SKIP_UNLESS(haveModelRoms("PC-1500") && haveModelRoms("PC-1500A"), "Sharp ROMs missing");
    const Catalogue c = catalogueWithModules();
    for (const char* model : {"PC-1500", "PC-1500A"})
        for (const bool plugged : {true, false}) {
            std::vector<PeripheralRequest> peripherals;
            if (plugged) peripherals.push_back(moduleRequest("CE-157", "slot-1"));
            auto m = bootedSharp(c, model, std::move(peripherals));
            CHECK(m != nullptr);
            if (!m) continue;
            CHECK_EQ(int(memoryOf(*m).peek(0x785D)), plugged ? 0x00 : 0xFF);
            if (plugged) CHECK_EQ(int(memoryOf(*m).peek(0x785E)), 0x82);
            runProgram(*m, "10 WAIT 0:PRINT CHR$ 177:GOTO 10");
            m->advance(secondsTicks(*m, 1));
            CHECK((glyph(*sharp::pc1500Of(*m), 0) == kKanaA) == plugged);
        }
}

// The marker of the export models, port B bit 3 of the LH5811: 0 on the
// Japanese ones, whatever was written to the port.
TEST(export_marker) {
    SKIP_UNLESS(haveModelRoms("PC-1500"), "Sharp ROMs missing");
    const Catalogue c = catalogueWithModules();
    for (const auto& [model, bit] : {std::pair{"PC-1500", 0x08}, {"PC-1500A", 0x08}, {"PC-1500D", 0x00}, {"PC-1501", 0x00}}) {
        auto m = buildSharp(c, model);
        CHECK(m != nullptr);
        if (!m) continue;
        PC1500Memory& mem = sharp::pc1500Of(*m)->memory();
        for (const uint8_t written : {0x00, 0xFF}) {
            mem.writeME1(0xF00F, written);
            CHECK_EQ(int(mem.readME1(0xF00F) & 0x08), bit);
        }
    }
}

// The Japanese models: the key left of Z goes to kana and back with a CE-157,
// and does nothing without one. On the export models it is SML either way.
TEST(kana_key) {
    SKIP_UNLESS(haveModelRoms("PC-1500") && haveModelRoms("PC-1500A"), "Sharp ROMs missing");
    const Catalogue c = catalogueWithModules();
    struct Case { const char* model; bool japanese; uint16_t ram; };
    for (const Case k : {Case{"PC-1500", false, 0x4800}, Case{"PC-1500A", false, 0x5800},
                         Case{"PC-1500D", true, 0x4800}, Case{"PC-1501", true, 0x5800}})
        for (const bool plugged : {true, false}) {
            std::vector<PeripheralRequest> peripherals;
            if (plugged) peripherals.push_back(moduleRequest("CE-157", "slot-1"));
            auto m = bootedSharp(c, k.model, std::move(peripherals));
            CHECK(m != nullptr);
            if (!m) continue;
            if (plugged) {   // the module's RAM where the export model has it
                const uint8_t v = 0x77;
                CHECK(memoryOf(*m).writeBuiltIn(k.ram, &v, 1).stored);
                CHECK_EQ(int(moduleIn(*m, 1)->debugImage()[0]), 0x77);
            }
            const bool kana = k.japanese && plugged;
            tap(*m, "sml");
            CHECK_EQ(indicatorOn(*m, "KANA"), kana);
            CHECK_EQ(indicatorOn(*m, "SMALL"), !k.japanese);
            tap(*m, "e");
            CHECK_EQ(glyph(*sharp::pc1500Of(*m), 0) == kKanaA, kana);
            tap(*m, "sml");
            CHECK(!indicatorOn(*m, "KANA") && !indicatorOn(*m, "SMALL"));
        }
}

// The CE-158's ROM is at the same addresses with PV = 1.
TEST(ce157_beside_the_ce158) {
    SKIP_UNLESS(haveModelRoms("PC-1500"), "Sharp ROMs missing");
    const Catalogue c = catalogueWithModules();
    std::vector<PeripheralRequest> peripherals;
    peripherals.push_back(request(c, "CE-158", "interface"));
    peripherals.push_back(moduleRequest("CE-157", "slot-1"));
    auto m = bootedSharp(c, "PC-1500", std::move(peripherals));
    CHECK(m != nullptr);
    if (!m) return;
    CHECK_EQ(int(memoryOf(*m).peek(0x785D)), 0x00);
    PC1500Memory& mem = sharp::pc1500Of(*m)->memory();
    const auto& ce158 = *testRomSet()->bytes("CE-158.ROM");
    const auto& module = moduleIn(*m, 1)->debugImage();
    int differing = 0;
    for (uint16_t i = 0; i < kRomSize; ++i) {
        const uint16_t addr = uint16_t(0x8000 + i);
        mem.updatePUPV(false, /*pv=*/true);
        const uint8_t high = mem.readME0(addr);
        mem.updatePUPV(false, /*pv=*/false);
        const uint8_t low = mem.readME0(addr);
        differing += high != ce158[i] || low != module[kRamSize + i];
    }
    CHECK_EQ(differing, 0);
}

} // namespace
