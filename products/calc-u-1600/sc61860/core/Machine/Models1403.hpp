#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "Board/Sc61860Keyboard.hpp"
#include "Board/Sc61860Lcd.hpp"
#include "Board/Board.hpp"
#include "Debug/Inspect/Port11Plugs.hpp"
#include "Machine/ModelTables.hpp"
#include "Machine/RamCard.hpp"
#include "Program/ProgramMemory.hpp"
#include "debugger/Inspector.hpp"
#include "machine/Descriptor.hpp"

// The SC61860 models, one row each: all that sets a model apart. The
// catalogues, the builder, the machine and the app layer read it; none of
// them names a model.

namespace c1403 {

inline constexpr const char* kPc1403H = "PC-1403H";
inline constexpr const char* kPc1403 = "PC-1403";
inline constexpr const char* kPc1401 = "PC-1401";
inline constexpr const char* kPc1402 = "PC-1402";
inline constexpr const char* kPc1421 = "PC-1421";
inline constexpr const char* kPc1350 = "PC-1350";
inline constexpr const char* kPc1350J = "PC-1350J";
inline constexpr const char* kPc1360 = "PC-1360";
inline constexpr const char* kPc1261 = "PC-1261";
inline constexpr const char* kPc1460 = "PC-1460";
inline constexpr const char* kPc1475 = "PC-1475";

struct Model1403 {
    using MakeInspector = std::unique_ptr<calcu::debugger::InspectorViews> (*)(const Board&, const Model1403&,
                                                                               std::function<Port11Plugs()>);

    const char* id = nullptr;
    const char* group = nullptr;   // the models with the same firmware (MachineDescriptor::group)
    // A Japanese model: the export model whose ROM and boards it has. Its
    // matrix's jumper is open; closed, the ROM is the export model's.
    const char* exportModel = nullptr;
    std::uint16_t traceModel = 0;  // the trace header's
    bool gui = true;               // in the GUIs' catalogue: it has a faceplate

    // ── The hardware ──
    const char* cpu = nullptr;
    const BoardSpec* board = nullptr;   // the wiring (Board/BoardSpecs)
    std::uint32_t cyclesPerSecond = 0;
    const Sc61860Keyboard::Matrix* keys = nullptr;
    const Sc61860Lcd::Panel* panel = nullptr;
    // The ROM versions, the default first, each with the CPU ROM first; a
    // model with one version has it without an id and offers no choice.
    const std::vector<calcu::machine::VariantDescriptor>* roms = nullptr;
    // The RAM, [ramStart, ramEnd); with card slots: the most the cards can fill.
    std::uint16_t ramStart = 0;
    std::uint32_t ramEnd = 0;
    std::uint32_t ramBesideCards = 0;   // with card slots: the bytes of RAM of its own
    bool drives = false;   // its 11-pin port drives IO1 and IO2, which the CE-140F needs

    // ── The ROM ──
    const SystemRam* systemRam = nullptr;   // the program loaders'
    const BasicDialect* basic = nullptr;    // the program loaders'
    // The CPU ROM's key scan routine and its only RTN, which the machine watches.
    std::uint16_t keyScan = 0, keyScanReturn = 0;
    // The key held with the RESET button so that the ROM keeps the RAM.
    const char* resetKey = "cce";
    // A ROM flag set while it counts the last key's release (mask 0: none);
    // a key pressed before it clears is taken for the last one still held.
    std::uint16_t keyHeldAddress = 0;
    std::uint8_t keyHeldMask = 0;
    // With a slide switch: the cell whose low nibble the ROM's key wait sets to
    // the slide's mode (Sc61860Keyboard::slideMode).
    std::uint16_t slideModeAddress = 0;
    // With card slots: the ROM's mark in (20) of an orderly OFF with the POWER
    // switch, A5 in (21-27) beside it.
    std::uint8_t powerOffMark = 0xA5;
    // The key that answers the ROM's question after a cold start, whether to
    // clear the memory (with card slots: a card it does not know); null: it
    // asks nothing.
    const char* coldStartAnswer = nullptr;
    // The settings' startup preset of a fresh install, on the first model of
    // its group; empty: none.
    const char* startupPreset = "";
    const FontSpec* font = nullptr;
    std::span<const CharKey> charKeys;        // characters on other keys than the PC-1403's
    std::span<const CodeRange> passThrough;   // the ROM code the debugger's steps pass through
    MakeInspector inspector = nullptr;        // null: no views
    bool financial = false;   // financial functions: their work cells lie before the system RAM

    // The RAM card slots, slot-1 on, and their pin-out, by the board's wiring.
    int cardSlots() const { return RamCards::slotCount(board->cards); }
    const char* cardPinOut() const {
        switch (board->cards) {
        case RamCards::Layout::BelowRam: return kRamCard1350PinOut;
        case RamCards::Layout::PagedPair: return kRamCard1475PinOut;
        default: return kRamCardPinOut;
        }
    }
    // The bytes of RAM of its own, up to ramEnd.
    std::uint32_t ownRam() const { return cardSlots() ? ramBesideCards : ramEnd - ramStart; }
};

// The models, the PC-1403H first (the fallback).
const std::vector<Model1403>& models();
const Model1403* modelOf(const std::string& id);

// The model's board without its ROMs, its buzzer sampled at `soundRate` (0:
// none); buildBoard: with them (`roms` in the order of the version's).
Board makeBoard(const Model1403&, int soundRate = 0);
std::unique_ptr<Board> buildBoard(const Model1403&, std::span<const std::span<const std::uint8_t>> roms,
                                  int soundRate = 0);

} // namespace c1403
