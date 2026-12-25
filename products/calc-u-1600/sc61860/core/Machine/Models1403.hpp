#pragma once
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "Board/Sc61860Keyboard.hpp"
#include "Board/Sc61860Lcd.hpp"
#include "Board/Sc61860Board.hpp"
#include "Machine/RamCard.hpp"
#include "Program/ProgramMemory.hpp"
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

struct Model1403 {
    // Board B (Board1403): the gate array and ROM banks. Board1401 and
    // Board1261: none of them. Board1360: its own gate array and banks.
    // Board1350: a gate array, no banks.
    enum class Board { B, Pc1401, Pc1360, Pc1261, Pc1350 };

    const char* id;
    const char* group;   // the models with the same firmware (MachineDescriptor::group)
    const char* cpu;
    Board board;
    std::uint32_t cyclesPerSecond;
    const Sc61860Keyboard::Matrix* keys;
    const Sc61860Lcd::Panel* panel;
    // The ROM versions, the default first, each with the CPU ROM first; a
    // model with one version has it without an id and offers no choice.
    const std::vector<calcu::machine::VariantDescriptor>* roms;
    std::uint8_t firstBank;   // the latch value of the first ROM bank (0 without banks)
    // The RAM, [ramStart, ramEnd) (with card slots: the most the cards can
    // fill), the ROM's system RAM and its BASIC, the program loaders'.
    std::uint16_t ramStart;
    std::uint32_t ramEnd;
    const SystemRam* systemRam;
    const BasicDialect* basic;
    // The CPU ROM's key scan routine and its only RTN, which the machine
    // watches; the trace header's model.
    std::uint16_t keyScan, keyScanReturn;
    std::uint16_t traceModel;
    bool drives;      // its 11-pin port drives IO1 and IO2, which the CE-140F needs
    int cardSlots;    // the RAM card slots, slot-1 on
    bool financial;   // financial functions: their work cells lie before the system RAM
    bool gui;         // in the GUIs' catalogue: it has a faceplate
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
    const char* cardPinOut = kRamCardPinOut;   // the card slots'
    // A Japanese model: the export model whose ROM and boards it has. Its
    // matrix's jumper is open; closed, the ROM is the export model's.
    const char* exportModel = nullptr;
};

// The models, the PC-1403H first (the fallback).
const std::vector<Model1403>& models();
const Model1403* modelOf(const std::string& id);

// The model's board with its ROMs (`roms` in the order of the version's), its
// buzzer sampled at `soundRate` (0: none).
std::unique_ptr<Sc61860Board> buildBoard(const Model1403&, std::span<const std::span<const std::uint8_t>> roms,
                                         int soundRate = 0);

} // namespace c1403
