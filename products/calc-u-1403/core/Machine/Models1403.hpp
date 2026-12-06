#pragma once
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "Board1403/Keyboard1403.hpp"
#include "Board1403/Lcd1403.hpp"
#include "Board1403/Sc61860Board.hpp"
#include "Program/ProgramMemory.hpp"
#include "machine/Descriptor.hpp"

// Calc-U-1403's models, one row each: all that sets a model apart. The
// catalogues, the builder, the machine and the app layer read it; none of
// them names a model.

namespace c1403 {

inline constexpr const char* kPc1403H = "PC-1403H";
inline constexpr const char* kPc1403 = "PC-1403";
inline constexpr const char* kPc1401 = "PC-1401";
inline constexpr const char* kPc1402 = "PC-1402";
inline constexpr const char* kPc1421 = "PC-1421";

struct Model1403 {
    // Board B (Board1403): the gate array, ROM banks, and the 11-pin port's
    // IO1 and IO2, which the drives need. Board1401: none of them.
    enum class Board { B, Pc1401 };

    const char* id;
    const char* cpu;
    Board board;
    std::uint32_t cyclesPerSecond;
    const Keyboard1403::Matrix* keys;
    const Lcd1403::Panel* panel;
    const std::vector<calcu::machine::RomEntry>* roms;   // the CPU ROM first
    // The RAM, [ramStart, ramEnd), the ROM's system RAM and its BASIC.
    std::uint16_t ramStart;
    std::uint32_t ramEnd;
    const SystemRam* systemRam;
    const BasicDialect* basic;
    // The CPU ROM's key scan routine and its only RTN, which the machine
    // watches; the trace header's model.
    std::uint16_t keyScan, keyScanReturn;
    std::uint16_t traceModel;
    bool inspector;   // the INSPECTOR's views know its system RAM
    bool gui;         // in the GUIs' catalogue: it has a faceplate
};

// The models, the PC-1403H first (the fallback).
const std::vector<Model1403>& models();
const Model1403* modelOf(const std::string& id);

// The model's board with its ROMs (`roms` in the order of the row's), its
// buzzer sampled at `soundRate` (0: none).
std::unique_ptr<Sc61860Board> buildBoard(const Model1403&, std::span<const std::span<const std::uint8_t>> roms,
                                         int soundRate = 0);

} // namespace c1403
