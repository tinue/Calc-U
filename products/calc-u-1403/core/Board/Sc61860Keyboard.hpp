#pragma once
#include <cstdint>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The key matrix of an SC61860 board: phase-1 keys between two IA lines,
// phase-2 keys between a strobe and an IA line; BRK (TEST 08) outside the
// matrix; the POWER switch, where there is one. The strobes and the switch
// are the board's:
//   PC-1403/1403H  KO1-KO7, the gate-array latch 3E00; OFF joins IA7 and IA8
//   PC-1401/1402/1421  IB1-IB6, the CPU's port IB; OFF makes IB1 read high
//   PC-1360  KS1-KS8, the gate-array register 3E00; no switch: its OFF key
//            joins IA7 and IA8; the export model's jumper joins KS8 and IA7
// PC-1403-Ref PC-140x/PC-140x-Keyboard.md (matrices, emulator model),
// PC-1350-1360/PC-1360-Memory-Map.md (Key matrix). Key names are those of
// the faceplate's key wells (app/Faceplate1403Layout); the PC-1360 has no
// faceplate, its names follow the PC-1403's.

namespace c1403 {

class Sc61860Keyboard {
public:
    // A key of the matrix: its strobe (a phase-2 line, or an IA line for a
    // phase-1 key) and its sense line, both 0-based.
    struct Key {
        const char* name;
        bool phase2;
        std::uint8_t strobe, sense;
    };
    // Where the POWER switch at OFF shows.
    enum class PowerSwitch { JoinsIa7Ia8, RaisesIb1, None };
    struct Matrix {
        std::span<const Key> keys;
        PowerSwitch power;
        const Key* jumper = nullptr;   // a strobe and a sense line always joined
    };
    static const Matrix& pc1403();   // PC-1403 and PC-1403H
    static const Matrix& pc1401();   // PC-1401 and PC-1402
    static const Matrix& pc1421();
    static const Matrix& pc1360();
    static constexpr const char* kBrk = "brk";
    // Every key name of `m`, BRK included.
    static std::vector<std::string> names(const Matrix& m);

    explicit Sc61860Keyboard(const Matrix& m) : matrix_(&m) {}
    const Matrix& matrix() const { return *matrix_; }

    bool press(std::string_view name, bool down);   // false: no such key
    bool brk() const { return brk_; }
    bool anyHeld() const { return !held_.empty(); }
    void setPowerSwitchOff(bool off) { powerOff_ = off; }
    bool powerSwitchOff() const { return powerOff_; }

    // The IA pins as INA reads them: the lines the CPU drives (the IA latch
    // as last put out), plus every line a closed key joins to a driven one.
    // `phase2Driven`: the phase-2 strobes driven high (bit n: line n + 1).
    std::uint8_t senseIa(std::uint8_t iaDriven, std::uint8_t phase2Driven) const;

private:
    const Matrix* matrix_;
    std::set<std::size_t> held_;   // indexes into the matrix's keys
    bool brk_ = false;
    bool powerOff_ = false;
};

} // namespace c1403
