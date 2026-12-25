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
//   PC-1403/1403H/1460  KO1-KO7, the gate-array latch 3E00; OFF joins IA7 and IA8
//   PC-1401/1402/1421  IB1-IB6, the CPU's port IB; OFF makes IB1 read high
//   PC-1350  KO1-KO7, the gate-array register 7E00; OFF joins IA7 and IA8;
//            the export model's link joins KO7 and IA8
//   PC-1360  KS1-KS8, the gate-array register 3E00; OFF joins IA7 and IA8;
//            the export model's jumper joins KS8 and IA7
//   PC-1261  IB1-IB3; the slide switch RSV/PRO/RUN/OFF joins IB4 with IB1,
//            IB2, nothing or IA8 [ROM:pc1261/cpu-1261.rom@18DA], a strap of
//            the export model IB4 with IB3 [ROM:pc1261/cpu-1261.rom@191A]
// PC-1403-Ref PC-140x/PC-140x-Keyboard.md (matrices, emulator model),
// PC-1350-1360/PC-1360-Memory-Map.md (Key matrix). Key names are those of
// the faceplate's key wells (app/Faceplate1403Layout).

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
    enum class PowerSwitch { JoinsIa7Ia8, RaisesIb1, JoinsIb4Ia8 };
    // A position of the mode slide switch, set as a key: pressing it leaves
    // the slide there. The IB line (0-based) it joins with IB4, or none.
    // kMode operates the slide as the MODE key of other machines (modeKey).
    struct Position {
        const char* name;
        std::uint8_t joins;   // a bit mask of IB1-IB3; 0: none
        std::uint8_t mode;    // the ROM's value for it (slideMode)
    };
    struct Matrix {
        std::span<const Key> keys;
        PowerSwitch power;
        const Key* jumper = nullptr;   // a strobe and a sense line joined (setJumper)
        // Of the slide switch in its order on the machine, from OFF's side:
        // RUN (a new machine's), PRO, RSV.
        std::span<const Position> positions = {};
    };
    static const Matrix& pc1403();   // PC-1403 and PC-1403H
    static const Matrix& pc1460();
    static const Matrix& pc1401();   // PC-1401 and PC-1402
    static const Matrix& pc1421();
    static const Matrix& pc1350();
    static const Matrix& pc1360();
    static const Matrix& pc1475();
    static const Matrix& pc1261();
    static constexpr const char* kBrk = "brk";
    static constexpr const char* kMode = "mode";   // see modeKey
    // Every key name of `m`, BRK, the slide switch's positions and its MODE
    // included.
    static std::vector<std::string> names(const Matrix& m);

    explicit Sc61860Keyboard(const Matrix& m) : matrix_(&m) {}
    const Matrix& matrix() const { return *matrix_; }

    bool press(std::string_view name, bool down);   // false: no such key
    bool brk() const { return brk_; }
    bool anyHeld() const { return !held_.empty(); }
    void setPowerSwitchOff(bool off) { powerOff_ = off; }
    bool powerSwitchOff() const { return powerOff_; }
    // The matrix's jumper, closed unless told otherwise: the export model.
    void setJumper(bool closed) { jumper_ = closed; }
    // MODE on a machine with a slide switch, which has no such key: RUN and PRO
    // in turn, `shifted` (its SHIFT is lit) to RSV, from there back to RUN.
    // Nothing at OFF.
    void modeKey(bool shifted);
    // Where the slide switch is: a position's name, "off" at OFF; empty on a
    // machine without one.
    static constexpr const char* kSlideOff = "off";
    std::string slidePosition() const {
        if (matrix_->positions.empty()) return {};
        return powerOff_ ? kSlideOff : matrix_->positions[position_].name;
    }
    // The IB lines the slide switch joins with IB4 where it is now; none at OFF.
    std::uint8_t slideJoins() const {
        return powerOff_ || matrix_->positions.empty() ? 0 : matrix_->positions[position_].joins;
    }
    // The ROM's mode where the slide switch is now [ROM:pc1261/cpu-1261.rom@18DA];
    // only on a machine with one.
    static constexpr std::uint8_t kSlideOffMode = 4;
    std::uint8_t slideMode() const { return powerOff_ ? kSlideOffMode : matrix_->positions[position_].mode; }

    // The IA pins as INA reads them: the lines the CPU drives (the IA latch
    // as last put out), plus every line a closed key joins to a driven one.
    // `phase2Driven`: the phase-2 strobes driven high (bit n: line n + 1).
    std::uint8_t senseIa(std::uint8_t iaDriven, std::uint8_t phase2Driven) const;

private:
    const Matrix* matrix_;
    std::set<std::size_t> held_;   // indexes into the matrix's keys
    std::size_t position_ = 0;     // of the slide switch, into the matrix's positions
    bool brk_ = false;
    bool powerOff_ = false;
    bool jumper_ = true;
};

} // namespace c1403
