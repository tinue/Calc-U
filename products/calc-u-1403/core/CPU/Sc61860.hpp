#pragma once
#include <array>
#include <cstdint>
#include <span>

// The Sharp SC61860 (ESR-H), the CPU of the PC-1401/1402/1403/1421 and their
// relatives. Facts: PC-1403-Ref CPU/ (instruction set, programmer's model,
// ports and timers). Cycle counts and lengths come from the generated table
// Sc61860Opcodes.inc (tools/gen_opcodes.py); this class holds the behaviour.
//
// On the chip, so here: the 96 bytes of internal RAM (registers, stack, port
// latches 5C-5F), the 8 KB mask ROM at 0000-1FFF, the 2 ms and 512 ms timer
// flags, and the control port's halt (b2) and power-off (b3). Everything
// outside the chip is the board's, through Sc61860Bus.
//
// Behaviour that no primary source or ROM test confirms is marked unverified
// where it is made (LOOP, TEST and the timer flags, CUP/CDN, the BCD
// correction, STH).

namespace c1403 {

// The board around the CPU.
class Sc61860Bus {
public:
    virtual ~Sc61860Bus() = default;
    // External memory, 2000-FFFF (0000-1FFF is the CPU's own ROM).
    virtual std::uint8_t read(std::uint16_t address) = 0;
    virtual void write(std::uint16_t address, std::uint8_t value) = 0;
    // The pins of ports IA and IB as INA/INB read them.
    virtual std::uint8_t inA() = 0;
    virtual std::uint8_t inB() = 0;
    // A latch copied to its pins (OUTA, OUTB, OUTF, OUTC).
    virtual void outA(std::uint8_t) {}
    virtual void outB(std::uint8_t) {}
    virtual void outF(std::uint8_t) {}
    virtual void outC(std::uint8_t) {}
    // The TEST inputs that are not the CPU's timers: 08 ON/BRK (Kon),
    // 40 (RESET, unverified), 80 Xin.
    virtual std::uint8_t testInputs() = 0;
    // Xin `after` cycles into the instruction: CUP and CDN poll it as their
    // time passes (4 cycles a poll), before the board is told that time.
    virtual bool xin(std::uint32_t /*after*/) { return false; }
    // A key holds a sense line: what wakes a halted CPU.
    virtual bool keyHeld() = 0;
};

// What an instruction reads and writes, for the debugger's watches: internal
// RAM, and memory through DP, BA (DATA) or the PC (MVMP, LDPC), with the
// value read or written. Fetching an opcode or an operand is no access.
class Sc61860Accesses {
public:
    enum class Space { Memory, Iram };
    virtual void access(Space, std::uint16_t address, bool write, std::uint8_t value) = 0;

protected:
    ~Sc61860Accesses() = default;
};

// What follows an opcode, for a decoder.
enum class OpcodeOperand : std::uint8_t {
    None,
    Byte,       // n
    Word,       // nm, high byte first
    Lp,         // LP: the opcode's low 6 bits
    Cal,        // CAL: the opcode's low 5 bits and n, an address in 0000-1FFF
    Forward,    // a relative jump: the opcode's address + 1 + n
    Backward,   // the opcode's address + 1 - n
    Case1,      // the count n, the return address nm
    Case2,      // the entries the CASE1 before it counted, then the default
};

struct OpcodeInfo {
    const char* mnemonic;
    std::uint8_t bytes;
    std::uint8_t cycles;        // a jump not taken; every other instruction
    std::uint8_t cyclesTaken;   // a jump taken
    std::uint8_t perRepeat;     // added for each d (I, J, the WAIT operand, CASE entries)
    bool documented;
    OpcodeOperand operand;
    const char* sc61;           // the SC61 cross assembler's mnemonic; null: it has none
};
const OpcodeInfo& opcodeInfo(std::uint8_t opcode);

class Sc61860 {
public:
    // Internal RAM addresses of the registers and latches.
    static constexpr std::uint8_t kI = 0x00, kJ = 0x01, kA = 0x02, kB = 0x03, kXL = 0x04, kXH = 0x05, kYL = 0x06,
                                  kYH = 0x07, kK = 0x08, kL = 0x09, kM = 0x0A, kN = 0x0B, kIA = 0x5C, kIB = 0x5D,
                                  kFO = 0x5E, kControl = 0x5F;
    static constexpr std::size_t kRomSize = 0x2000;

    // `cyclesPerSecond`: crystal / 3 (PC-1403-Ref CPU/SC61860-Instruction-Set.md, Timing); the timers count in it.
    Sc61860(Sc61860Bus& bus, std::uint32_t cyclesPerSecond);

    // The mask ROM (8 KB; a shorter image leaves the rest FF).
    void loadRom(std::span<const std::uint8_t>);
    // Power-on reset: PC 0000, the pointers and flags 0, running. Internal RAM keeps its contents.
    void reset();

    // One instruction, or a piece of a halt; the cycles it took. A CPU that
    // is switched off returns 0.
    int step();

    // A halt that a key or ON ends now ends: what step() does first. True
    // when it woke; the debugger then checks the instruction that follows.
    bool wake();

    bool halted() const { return halted_; }
    bool off() const { return off_; }
    // The ON key on a switched-off machine: the CPU starts again at 0000.
    void powerOn();

    // State, for the board, the debugger and the trace.
    std::uint16_t pc() const { return pc_; }
    std::uint16_t dp() const { return dp_; }
    std::uint8_t p() const { return p_; }
    std::uint8_t q() const { return q_; }
    std::uint8_t r() const { return r_; }
    bool carry() const { return c_; }
    bool zero() const { return z_; }
    std::uint64_t retired() const { return retired_; }   // instructions carried out
    // Every access of the instructions from now on, or none (nullptr): the
    // watches' path; without it the instructions run as they always do.
    void setAccesses(Sc61860Accesses* a) { accesses_ = a; }
    std::uint8_t ram(std::uint8_t a) const { return ram_[a & 0x7F]; }
    void setRam(std::uint8_t a, std::uint8_t v) { ram_[a & 0x7F] = v; }
    std::uint8_t rom(std::uint16_t a) const { return rom_[a & 0x1FFF]; }

    // For the tests.
    void setPc(std::uint16_t v) { pc_ = v; }
    void setDp(std::uint16_t v) { dp_ = v; }
    void setP(std::uint8_t v) { p_ = v & 0x7F; }
    void setQ(std::uint8_t v) { q_ = v & 0x7F; }
    void setR(std::uint8_t v) { r_ = v & 0x7F; }
    void setFlags(bool c, bool z) { c_ = c; z_ = z; }

private:
    // The timer flags as TEST sees them, without clearing them.
    std::uint8_t timerFlags() const { return static_cast<std::uint8_t>((flag512_ ? 1 : 0) | (flag2_ ? 2 : 0)); }
    std::uint8_t fetch();
    std::uint16_t fetch16();
    std::uint8_t readMemory(std::uint16_t);   // through DP: the ROM shows its high address byte
    void tick(int cycles);   // the timers
    void control(std::uint8_t value);
    // How an instruction reaches internal RAM and memory: directly, or with
    // every access reported (Sc61860.cpp).
    struct Direct;
    struct Reported;
    // The instruction at pc_ (opcode already fetched): true when a jump was
    // taken; `repeats` the d of its cycle count.
    template <class Ram>
    bool execute(std::uint8_t op, unsigned& repeats, Ram& m);

    Sc61860Bus& bus_;
    std::array<std::uint8_t, kRomSize> rom_{};
    std::array<std::uint8_t, 0x80> ram_{};
    std::uint16_t pc_ = 0, dp_ = 0;
    std::uint8_t p_ = 0, q_ = 0, r_ = 0;
    bool c_ = false, z_ = false;
    std::uint8_t h_ = 0;           // the hidden H register (LIIH)
    std::uint8_t caseCount_ = 0;   // CASE1's count for the CASE2 that follows
    std::uint64_t retired_ = 0;
    Sc61860Accesses* accesses_ = nullptr;
    // Timers: the 2 ms flag every period2_ cycles, the 512 ms flag every 256 of them.
    std::uint32_t period2_;
    std::uint32_t count2_ = 0;
    std::uint32_t count512_ = 0;
    bool flag2_ = false, flag512_ = false;
    bool halted_ = false, off_ = false;
};

} // namespace c1403
