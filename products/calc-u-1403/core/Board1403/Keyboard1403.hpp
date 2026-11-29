#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <vector>

// The PC-1403's key matrix: phase-1 keys between two IA lines, phase-2 keys
// between a gate-array strobe KO1-KO7 (latch 3E00) and an IA line; BRK
// (TEST 08) outside the matrix; the power switch, whose OFF position joins
// IA7 and IA8. PC-1403-Ref PC-140x/PC-140x-Keyboard.md (matrix, emulator model).
// Key names are those of the faceplate's key wells (app/Faceplate1403Layout).

namespace c1403 {

class Keyboard1403 {
public:
    // A key of the matrix: its strobe (a KO line, or an IA line for a
    // phase-1 key) and its sense line, both 0-based.
    struct Key {
        const char* name;
        bool strobeIsKo;
        std::uint8_t strobe, sense;
    };
    static const std::vector<Key>& keys();
    static constexpr const char* kBrk = "brk";
    // Every key name, BRK included.
    static std::vector<std::string> names();

    bool press(std::string_view name, bool down);   // false: no such key
    bool brk() const { return brk_; }
    bool anyHeld() const { return !held_.empty(); }
    void setPowerSwitchOff(bool off) { powerOff_ = off; }

    // The IA pins as INA reads them: the lines the CPU drives (the IA latch
    // as last put out), plus every line a closed key joins to a driven one.
    std::uint8_t senseIa(std::uint8_t iaDriven, std::uint8_t koDriven) const;

private:
    std::set<std::size_t> held_;   // indexes into keys()
    bool brk_ = false;
    bool powerOff_ = false;
};

} // namespace c1403
