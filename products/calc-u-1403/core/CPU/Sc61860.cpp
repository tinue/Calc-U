#include "CPU/Sc61860.hpp"

#include <algorithm>

namespace c1403 {

namespace {

// An opcode's cycles: a jump not taken (and every other instruction), a
// jump taken, and those added for each d (I, J, the WAIT operand, the
// entries CASE2 passes).
struct OpcodeCycles {
    std::uint8_t cycles;
    std::uint8_t cyclesTaken;
    std::uint8_t perRepeat;
};

constexpr OpcodeCycles kOpcodes[256] = {
#include "CPU/Sc61860Opcodes.inc"
};

// ADN, SBN, ADW, SBW: a binary add or subtract corrected as the Z80's DAA
// corrects it; a borrow of the -6 correction sets no carry. This differs from
// a digit-by-digit decimal sum only when a digit is A-F. Unverified on
// hardware (PC-1403-Ref CPU/SC61860-Programmers-Model.md, "Non-decimal digits").
std::uint8_t bcdAdd(std::uint8_t dst, std::uint8_t src, bool& carry) {
    const int sum = dst + src + (carry ? 1 : 0);
    const bool half = (dst & 0x0F) + (src & 0x0F) + (carry ? 1 : 0) > 0x0F;
    bool c = sum > 0xFF;
    const int v = sum & 0xFF;
    int r = ((v & 0x0F) > 9 || half) ? v + 6 : v;
    if (v > 0x99 || c) {
        r += 0x60;
        c = true;
    }
    carry = c;
    return static_cast<std::uint8_t>(r);
}

std::uint8_t bcdSub(std::uint8_t dst, std::uint8_t src, bool& borrow) {
    const int diff = dst - src - (borrow ? 1 : 0);
    const bool half = (dst & 0x0F) - (src & 0x0F) - (borrow ? 1 : 0) < 0;
    bool c = diff < 0;
    const int v = diff & 0xFF;
    int r = ((v & 0x0F) > 9 || half) ? v - 6 : v;
    if (v > 0x99 || c) {
        r -= 0x60;
        c = true;
    }
    borrow = c;
    return static_cast<std::uint8_t>(r);
}

} // namespace

Sc61860::Sc61860(Sc61860Bus& bus, std::uint32_t cyclesPerSecond)
    : bus_(bus), period2_(std::max<std::uint32_t>(1, cyclesPerSecond / 500)) {
    rom_.fill(0xFF);
}

void Sc61860::loadRom(std::span<const std::uint8_t> image) {
    rom_.fill(0xFF);
    std::copy_n(image.begin(), std::min(image.size(), rom_.size()), rom_.begin());
}

void Sc61860::reset() {
    pc_ = 0;
    dp_ = 0;
    p_ = q_ = r_ = 0;
    c_ = z_ = false;
    h_ = 0;
    caseCount_ = 0;
    halted_ = off_ = false;
}

void Sc61860::powerOn() {
    reset();
}

std::uint8_t Sc61860::fetch() {
    const std::uint16_t a = pc_;
    pc_ = static_cast<std::uint16_t>(pc_ + 1);
    return a < kRomSize ? rom_[a] : bus_.read(a);
}

std::uint16_t Sc61860::fetch16() {
    const std::uint8_t hi = fetch();
    return static_cast<std::uint16_t>((hi << 8) | fetch());
}

// The mask ROM cannot be read through DP: PEEK there gives INT(address/256)
// on the PC-1403 [S:SCHULZE-1403-SPB p.181], so the high address byte is what
// such a read returns here.
std::uint8_t Sc61860::readMemory(std::uint16_t a) {
    return a < kRomSize ? static_cast<std::uint8_t>(a >> 8) : bus_.read(a);
}

struct Sc61860::Direct {
    Sc61860& cpu;
    std::uint8_t& operator[](std::size_t a) { return cpu.ram_[a]; }
    std::uint8_t load(std::uint16_t a) { return cpu.readMemory(a); }
    void store(std::uint16_t a, std::uint8_t v) { cpu.bus_.write(a, v); }
    // DATA, MVMP and LDPC: through the program's address path, so the mask ROM is readable.
    std::uint8_t data(std::uint16_t a) { return a < kRomSize ? cpu.rom_[a] : cpu.bus_.read(a); }
};

// Internal RAM through a cell that reports its reads and writes. A cell
// read twice within an instruction (a flag taken from a result) is reported
// twice; the debugger keeps one hit of each kind per cell.
struct Sc61860::Reported {
    Sc61860& cpu;
    Sc61860Accesses& to;

    class Cell {
    public:
        Cell(Reported& r, std::size_t a) : r_(r), a_(a) {}
        Cell(const Cell&) = default;
        operator std::uint8_t() const {
            r_.to.access(Sc61860Accesses::Space::Iram, static_cast<std::uint16_t>(a_), false, r_.cpu.ram_[a_]);
            return r_.cpu.ram_[a_];
        }
        Cell& operator=(std::uint8_t v) {
            r_.to.access(Sc61860Accesses::Space::Iram, static_cast<std::uint16_t>(a_), true, v);
            r_.cpu.ram_[a_] = v;
            return *this;
        }
        Cell& operator=(const Cell& o) { return *this = static_cast<std::uint8_t>(o); }
        Cell& operator&=(std::uint8_t v) { return *this = static_cast<std::uint8_t>(static_cast<std::uint8_t>(*this) & v); }
        Cell& operator|=(std::uint8_t v) { return *this = static_cast<std::uint8_t>(static_cast<std::uint8_t>(*this) | v); }

    private:
        Reported& r_;
        std::size_t a_;
    };

    Cell operator[](std::size_t a) { return Cell(*this, a); }
    std::uint8_t load(std::uint16_t a) {
        const std::uint8_t v = cpu.readMemory(a);
        to.access(Sc61860Accesses::Space::Memory, a, false, v);
        return v;
    }
    void store(std::uint16_t a, std::uint8_t v) {
        to.access(Sc61860Accesses::Space::Memory, a, true, v);
        cpu.bus_.write(a, v);
    }
    std::uint8_t data(std::uint16_t a) {
        const std::uint8_t v = a < kRomSize ? cpu.rom_[a] : cpu.bus_.read(a);
        to.access(Sc61860Accesses::Space::Memory, a, false, v);
        return v;
    }
};

void Sc61860::tick(int cycles) {
    count2_ += static_cast<std::uint32_t>(cycles);
    while (count2_ >= period2_) {
        count2_ -= period2_;
        flag2_ = true;
        if (++count512_ >= 256) {
            count512_ = 0;
            flag512_ = true;
            halted_ = false;   // the 512 ms timer wakes a halt
        }
    }
}

// b1 resets the counters and the flags standing (so that a wait for the next
// 512 ms flag does not end on an old one); b2 stops the clock until a key or
// the 512 ms timer; b3 switches off. The rest is the board's (outC).
void Sc61860::control(std::uint8_t v) {
    if (v & 0x02) {
        count2_ = count512_ = 0;
        flag2_ = flag512_ = false;
    }
    if (v & 0x04) halted_ = true;
    if (v & 0x08) off_ = true;
    bus_.outC(v);
}

bool Sc61860::wake() {
    if (!halted_ || !(bus_.keyHeld() || (bus_.testInputs() & 0x08))) return false;
    halted_ = false;
    return true;
}

int Sc61860::step() {
    if (off_) return 0;
    if (halted_ && !wake()) {
        const int n = static_cast<int>(period2_ - count2_);   // to the next 2 ms
        tick(n);
        return n;
    }
    const std::uint8_t op = fetch();
    unsigned repeats = 0;
    bool taken;
    if (accesses_) {
        Reported m{*this, *accesses_};
        taken = execute(op, repeats, m);
    } else {
        Direct m{*this};
        taken = execute(op, repeats, m);
    }
    ++retired_;
    const OpcodeCycles& t = kOpcodes[op];
    const int n = (taken ? t.cyclesTaken : t.cycles) + static_cast<int>(t.perRepeat * repeats);
    tick(n);
    return n;
}

template <class Ram>
bool Sc61860::execute(std::uint8_t op, unsigned& d, Ram& m) {
    auto setZ = [&](std::uint8_t v) { z_ = v == 0; };
    auto push = [&](std::uint8_t v) {
        r_ = (r_ - 1) & 0x7F;
        m[r_] = v;
    };
    auto pop = [&]() -> std::uint8_t {
        const std::uint8_t v = m[r_];
        r_ = (r_ + 1) & 0x7F;
        return v;
    };
    auto exchange = [&](std::size_t a, std::size_t b) {
        const std::uint8_t t = m[a];
        m[a] = m[b];
        m[b] = t;
    };
    auto inc = [&](std::uint8_t reg) {
        const std::uint8_t v = static_cast<std::uint8_t>(m[reg] + 1);
        m[reg] = v;
        q_ = reg;
        z_ = v == 0;
        c_ = v == 0;
    };
    auto dec = [&](std::uint8_t reg) {
        const std::uint8_t v = static_cast<std::uint8_t>(m[reg] - 1);
        m[reg] = v;
        q_ = reg;
        z_ = v == 0;
        c_ = v == 0xFF;
    };
    // IX, DX, IY, DY and the forms that load (IXL, DXL) or store (IYS, DYS).
    enum class Through { None, Load, Store };
    auto stepPointer = [&](std::uint8_t lo, int delta, Through t) {
        const std::uint8_t hi = static_cast<std::uint8_t>(lo + 1);
        const std::uint16_t v = static_cast<std::uint16_t>((m[lo] | (m[hi] << 8)) + delta);
        m[lo] = static_cast<std::uint8_t>(v);
        m[hi] = static_cast<std::uint8_t>(v >> 8);
        dp_ = v;
        q_ = hi;
        if (t == Through::Load) m[kA] = m.load(dp_);
        if (t == Through::Store) m.store(dp_, m[kA]);
    };
    auto add = [&](auto&& dst, std::uint8_t v, bool withCarry) {
        const int s = dst + v + (withCarry && c_ ? 1 : 0);
        c_ = s > 0xFF;
        dst = static_cast<std::uint8_t>(s);
        setZ(dst);
    };
    auto sub = [&](auto&& dst, std::uint8_t v, bool withCarry) {
        const int s = dst - v - (withCarry && c_ ? 1 : 0);
        c_ = s < 0;
        dst = static_cast<std::uint8_t>(s);
        setZ(dst);
    };
    auto compare = [&](std::uint8_t a, std::uint8_t b) {
        c_ = a < b;
        z_ = a == b;
    };
    // Relative jumps: the distance counts from the operand's address.
    auto jumpRelative = [&](bool cond, bool forward) {
        const std::uint16_t base = pc_;
        const std::uint8_t n = fetch();
        if (cond) pc_ = static_cast<std::uint16_t>(forward ? base + n : base - n);
        return cond;
    };
    auto jumpAbsolute = [&](bool cond) {
        const std::uint16_t a = fetch16();
        if (cond) pc_ = a;
        return false;   // the same cycles either way
    };
    auto call = [&](std::uint16_t target) {
        push(static_cast<std::uint8_t>(pc_ >> 8));
        push(static_cast<std::uint8_t>(pc_));
        pc_ = target;
    };
    // (DP) & n, | n or the test, with the old (DP) kept at (R-1).
    auto dpLogic = [&](int kind) {
        const std::uint8_t n = fetch();
        std::uint8_t v = m.load(dp_);
        m[(r_ - 1) & 0x7F] = v;
        if (kind == 0) m.store(dp_, v = static_cast<std::uint8_t>(v & n));
        else if (kind == 1) m.store(dp_, v = static_cast<std::uint8_t>(v | n));
        else v = static_cast<std::uint8_t>(v & n);
        setZ(v);
    };

    if (op >= 0x80 && op <= 0xBF) {   // LP l
        p_ = op & 0x3F;
        return false;
    }
    if (op >= 0xE0) {   // CAL ln: a call into 0000-1FFF
        const std::uint16_t target = static_cast<std::uint16_t>(((op & 0x1F) << 8) | fetch());
        call(target);
        return false;
    }

    switch (op) {
    case 0x00: m[kI] = fetch(); return false;   // LII
    case 0x01: m[kJ] = fetch(); return false;   // LIJ
    case 0x02: m[kA] = fetch(); return false;   // LIA
    case 0x03: m[kB] = fetch(); return false;   // LIB
    case 0x04: stepPointer(kXL, 1, Through::None); return false;    // IX
    case 0x05: stepPointer(kXL, -1, Through::None); return false;   // DX
    case 0x06: stepPointer(kYL, 1, Through::None); return false;    // IY
    case 0x07: stepPointer(kYL, -1, Through::None); return false;   // DY
    case 0x08: case 0x0A: {   // MVW, MVB
        d = m[op == 0x08 ? kI : kJ];
        for (unsigned i = 0; i <= d; ++i) {
            m[p_] = m[q_];
            p_ = (p_ + 1) & 0x7F;
            q_ = (q_ + 1) & 0x7F;
        }
        return false;
    }
    case 0x09: case 0x0B: {   // EXW, EXB
        d = m[op == 0x09 ? kI : kJ];
        for (unsigned i = 0; i <= d; ++i) {
            exchange(p_, q_);
            p_ = (p_ + 1) & 0x7F;
            q_ = (q_ + 1) & 0x7F;
        }
        return false;
    }
    case 0x0C: case 0x0D: {   // ADN, SBN: A into the number ending at P, downward
        d = m[kI];
        std::uint8_t src = m[kA];
        bool c = false, allZero = true;
        for (unsigned i = 0; i <= d; ++i) {
            m[p_] = op == 0x0C ? bcdAdd(m[p_], src, c) : bcdSub(m[p_], src, c);
            if (m[p_]) allZero = false;
            p_ = (p_ - 1) & 0x7F;
            src = 0;
        }
        c_ = c;
        z_ = allZero;
        return false;
    }
    case 0x0E: case 0x0F: {   // ADW, SBW: (Q) into (P), downward
        d = m[kI];
        bool c = false, allZero = true;
        for (unsigned i = 0; i <= d; ++i) {
            m[p_] = op == 0x0E ? bcdAdd(m[p_], m[q_], c) : bcdSub(m[p_], m[q_], c);
            if (m[p_]) allZero = false;
            p_ = (p_ - 1) & 0x7F;
            q_ = (q_ - 1) & 0x7F;
        }
        q_ = (q_ - 1) & 0x7F;
        c_ = c;
        z_ = allZero;
        return false;
    }
    case 0x10: dp_ = fetch16(); return false;   // LIDP
    case 0x11: dp_ = static_cast<std::uint16_t>((dp_ & 0xFF00) | fetch()); return false;   // LIDL
    case 0x12: p_ = fetch() & 0x7F; return false;   // LIP
    case 0x13: q_ = fetch() & 0x7F; return false;   // LIQ
    case 0x14: case 0x15: {   // ADB, SBB: BA into [P+1;P]
        const std::uint8_t p0 = p_, p1 = (p_ + 1) & 0x7F;
        int lo, hi;
        if (op == 0x14) {
            lo = m[p0] + m[kA];
            hi = m[p1] + m[kB] + (lo > 0xFF ? 1 : 0);
            c_ = hi > 0xFF;
        } else {
            lo = m[p0] - m[kA];
            hi = m[p1] - m[kB] - (lo < 0 ? 1 : 0);
            c_ = hi < 0;
        }
        m[p0] = static_cast<std::uint8_t>(lo);
        m[p1] = static_cast<std::uint8_t>(hi);
        z_ = m[p0] == 0 && m[p1] == 0;
        p_ = p1;
        return false;
    }
    case 0x18: case 0x1A: {   // MVWD, MVBD: (DP)... into (P)...
        d = m[op == 0x18 ? kI : kJ];
        for (unsigned i = 0; i <= d; ++i) {
            m[p_] = m.load(dp_);
            p_ = (p_ + 1) & 0x7F;
            if (i != d) dp_ = static_cast<std::uint16_t>(dp_ + 1);
        }
        return false;
    }
    case 0x19: case 0x1B: {   // EXWD, EXBD
        d = m[op == 0x19 ? kI : kJ];
        for (unsigned i = 0; i <= d; ++i) {
            const std::uint8_t t = m[p_];
            m[p_] = m.load(dp_);
            m.store(dp_, t);
            p_ = (p_ + 1) & 0x7F;
            if (i != d) dp_ = static_cast<std::uint16_t>(dp_ + 1);
        }
        return false;
    }
    case 0x1C: {   // SRW: a nibble right over I+1 bytes, upward
        d = m[kI];
        unsigned t = 0;
        for (unsigned i = 0; i <= d; ++i) {
            t |= m[p_];
            m[p_] = static_cast<std::uint8_t>(t >> 4);
            p_ = (p_ + 1) & 0x7F;
            t = (t << 8) & 0xF00;
        }
        return false;
    }
    case 0x1D: {   // SLW: a nibble left over I+1 bytes, downward
        d = m[kI];
        unsigned t = 0;
        for (unsigned i = 0; i <= d; ++i) {
            t |= static_cast<unsigned>(m[p_]) << 4;
            m[p_] = static_cast<std::uint8_t>(t);
            p_ = (p_ - 1) & 0x7F;
            t >>= 8;
        }
        return false;
    }
    case 0x1E: {   // FILM
        d = m[kI];
        for (unsigned i = 0; i <= d; ++i) {
            m[p_] = m[kA];
            p_ = (p_ + 1) & 0x7F;
        }
        return false;
    }
    case 0x1F: {   // FILD
        d = m[kI];
        for (unsigned i = 0; i <= d; ++i) {
            m.store(dp_, m[kA]);
            if (i != d) dp_ = static_cast<std::uint16_t>(dp_ + 1);
        }
        return false;
    }
    case 0x20: m[kA] = p_; return false;   // LDP
    case 0x21: m[kA] = q_; return false;   // LDQ
    case 0x22: m[kA] = r_; return false;   // LDR
    case 0x23: m[kA] = 0; h_ = 0; return false;   // CLRA
    case 0x24: stepPointer(kXL, 1, Through::Load); return false;     // IXL
    case 0x25: stepPointer(kXL, -1, Through::Load); return false;    // DXL
    case 0x26: stepPointer(kYL, 1, Through::Store); return false;    // IYS
    case 0x27: stepPointer(kYL, -1, Through::Store); return false;   // DYS
    case 0x28: return jumpRelative(!z_, true);    // JRNZP
    case 0x29: return jumpRelative(!z_, false);   // JRNZM
    case 0x2A: return jumpRelative(!c_, true);    // JRNCP
    case 0x2B: return jumpRelative(!c_, false);   // JRNCM
    case 0x2C: return jumpRelative(true, true);   // JRP
    case 0x2D: return jumpRelative(true, false);  // JRM
    case 0x2F: {   // LOOP n
        // Unverified: the counter is dropped only when the loop ends. The
        // PC-1403 reset path at 0065-0071 (PUSH, LOOP, PUSH, LOOP inside a
        // repeating loop) fits this reading (PC-1403-Ref Open-Questions.md).
        const std::uint16_t base = pc_;
        const std::uint8_t n = fetch();
        const std::uint8_t v = static_cast<std::uint8_t>(m[r_] - 1);
        m[r_] = v;
        z_ = v == 0;
        c_ = v == 0xFF;
        if (!c_) {
            pc_ = static_cast<std::uint16_t>(base - n);
            return true;
        }
        pop();
        return false;
    }
    case 0x30: p_ = m[kA] & 0x7F; h_ = m[kA]; return false;   // STP
    case 0x31: q_ = m[kA] & 0x7F; h_ = m[kA]; return false;   // STQ
    case 0x32: r_ = m[kA] & 0x7F; h_ = m[kA]; return false;   // STR
    case 0x33: h_ = m[kA]; return false;                     // STH (unverified: A to H)
    case 0x34: push(m[kA]); return false;                    // PUSH
    case 0x35: {   // DATA: I+1 bytes from BA, the mask ROM included
        d = m[kI];
        for (unsigned i = 0; i <= d; ++i) {
            const std::uint16_t a = static_cast<std::uint16_t>((m[kB] << 8) | m[kA]);
            m[p_] = m.data(a);
            p_ = (p_ + 1) & 0x7F;
            if (i != d) {
                const std::uint16_t next = static_cast<std::uint16_t>(a + 1);
                m[kA] = static_cast<std::uint8_t>(next);
                m[kB] = static_cast<std::uint8_t>(next >> 8);
            }
        }
        return false;
    }
    case 0x37: {   // RTN
        const std::uint8_t lo = pop();
        pc_ = static_cast<std::uint16_t>(lo | (pop() << 8));
        return false;
    }
    case 0x38: return jumpRelative(z_, true);    // JRZP
    case 0x39: return jumpRelative(z_, false);   // JRZM
    case 0x3A: return jumpRelative(c_, true);    // JRCP
    case 0x3B: return jumpRelative(c_, false);   // JRCM
    case 0x40: inc(kI); return false;
    case 0x41: dec(kI); return false;
    case 0x42: inc(kA); return false;
    case 0x43: dec(kA); return false;
    case 0x44: add(m[p_], m[kA], false); return false;   // ADM
    case 0x45: sub(m[p_], m[kA], false); return false;   // SBM
    case 0x46: m[p_] &= m[kA]; setZ(m[p_]); return false;   // ANMA
    case 0x47: m[p_] |= m[kA]; setZ(m[p_]); return false;   // ORMA
    case 0x48: inc(kK); return false;
    case 0x49: dec(kK); return false;
    case 0x4A: inc(kM); return false;
    case 0x4B: dec(kM); return false;
    case 0x4C: m[kA] = bus_.inA(); setZ(m[kA]); return false;   // INA
    case 0x4D: return false;                                    // NOPW
    case 0x4E: d = fetch(); return false;                       // WAIT n: 6 + n
    case 0x4F: case 0x6F: {   // CUP, CDN: wait up to I+1 polls for Xin to leave its level
        // Unverified: P counts the polls (the ROM reads the time waited with
        // LDP); Z is set when Xin ended low.
        const bool level = op == 0x6F;
        bool x = bus_.xin(1);
        d = 0;
        for (unsigned i = 0; i <= m[kI]; ++i) {
            p_ = (p_ + 1) & 0x7F;
            ++d;
            x = bus_.xin(1 + 4 * d);   // 1 + 4d cycles in all
            if (x != level) break;
        }
        z_ = !x;
        return false;
    }
    case 0x50: p_ = (p_ + 1) & 0x7F; return false;   // INCP
    case 0x51: p_ = (p_ - 1) & 0x7F; return false;   // DECP
    case 0x52: m.store(dp_, m[kA]); return false;   // STD
    case 0x53: m.store(dp_, m[p_]); return false;   // MVDM
    case 0x54: m[p_] = m.data(pc_); return false;   // MVMP: (PC+1), not skipped
    case 0x55: m[p_] = m.load(dp_); return false;   // MVMD
    case 0x56: m[kA] = m.data(pc_); return false;   // LDPC: (PC+1), not skipped
    case 0x57: m[kA] = m.load(dp_); return false;   // LDD
    case 0x58: m[kA] = static_cast<std::uint8_t>((m[kA] << 4) | (m[kA] >> 4)); return false;   // SWP
    case 0x59: m[kA] = m[p_]; return false;   // LDM
    case 0x5A: {   // SL
        const unsigned t = (static_cast<unsigned>(m[kA]) << 1) | (c_ ? 1u : 0u);
        c_ = (t & 0x100) != 0;
        m[kA] = static_cast<std::uint8_t>(t);
        return false;
    }
    case 0x5B: m[kA] = pop(); return false;   // POP
    case 0x5D: q_ = kIA; bus_.outA(m[kIA]); return false;   // OUTA
    case 0x5F: q_ = kFO; bus_.outF(m[kFO]); return false;   // OUTF
    case 0x60: m[p_] &= fetch(); setZ(m[p_]); return false;   // ANIM
    case 0x61: m[p_] |= fetch(); setZ(m[p_]); return false;   // ORIM
    case 0x62: setZ(static_cast<std::uint8_t>(m[p_] & fetch())); return false;   // TSIM
    case 0x63: compare(m[p_], fetch()); return false;   // CPIM
    case 0x64: m[kA] &= fetch(); setZ(m[kA]); return false;   // ANIA
    case 0x65: m[kA] |= fetch(); setZ(m[kA]); return false;   // ORIA
    case 0x66: setZ(static_cast<std::uint8_t>(m[kA] & fetch())); return false;   // TSIA
    case 0x67: compare(m[kA], fetch()); return false;   // CPIA
    case 0x69: {   // CASE2: the entries CASE1 counted, then the default
        d = caseCount_;
        for (unsigned i = 0; i < caseCount_; ++i) {
            const std::uint8_t v = fetch();
            const std::uint16_t a = fetch16();
            z_ = v == m[kA];
            if (z_) {
                pc_ = a;
                return false;
            }
        }
        pc_ = fetch16();
        return false;
    }
    case 0x6A: case 0xCE: return false;   // NOPT
    case 0x6B: {   // TEST n
        // Unverified: a timer flag reads once; TEST clears the flags it
        // tested and found set.
        const std::uint8_t n = fetch();
        const std::uint8_t t = static_cast<std::uint8_t>((timerFlags() | bus_.testInputs()) & n);
        if (t & 0x01) flag512_ = false;
        if (t & 0x02) flag2_ = false;
        setZ(t);
        return false;
    }
    case 0x70: add(m[p_], fetch(), false); return false;   // ADIM
    case 0x71: sub(m[p_], fetch(), false); return false;   // SBIM
    case 0x72: case 0x73: case 0x76: case 0x77: {   // LIIH n
        m[kI] = h_;
        h_ = fetch();
        z_ = false;
        return false;
    }
    case 0x74: add(m[kA], fetch(), false); return false;   // ADIA
    case 0x75: sub(m[kA], fetch(), false); return false;   // SBIA
    case 0x78: {   // CALL nm
        const std::uint16_t a = fetch16();
        call(a);
        return false;
    }
    case 0x79: return jumpAbsolute(true);   // JP
    case 0x7A: {   // CASE1: the count and the return address for the CASE2 that follows
        caseCount_ = fetch();
        const std::uint16_t ret = fetch16();
        push(static_cast<std::uint8_t>(ret >> 8));
        push(static_cast<std::uint8_t>(ret));
        return false;
    }
    case 0x7C: return jumpAbsolute(!z_);   // JPNZ
    case 0x7D: return jumpAbsolute(!c_);   // JPNC
    case 0x7E: return jumpAbsolute(z_);    // JPZ
    case 0x7F: return jumpAbsolute(c_);    // JPC
    case 0xC0: inc(kJ); return false;
    case 0xC1: dec(kJ); return false;
    case 0xC2: inc(kB); return false;
    case 0xC3: dec(kB); return false;
    case 0xC4: add(m[p_], m[kA], true); return false;   // ADCM
    case 0xC5: sub(m[p_], m[kA], true); return false;   // SBCM
    case 0xC6: setZ(static_cast<std::uint8_t>(m[p_] & m[kA])); return false;   // TSMA
    case 0xC7: compare(m[p_], m[kA]); return false;   // CPMA
    case 0xC8: inc(kL); return false;
    case 0xC9: dec(kL); return false;
    case 0xCA: inc(kN); return false;
    case 0xCB: dec(kN); return false;
    case 0xCC: m[kA] = bus_.inB(); setZ(m[kA]); return false;   // INB
    case 0xCD: case 0xD3: case 0xD9: return false;   // NOPW
    case 0xD0: c_ = true; z_ = true; return false;    // SC
    case 0xD1: c_ = false; z_ = true; return false;   // RC
    case 0xD2: {   // SR
        const unsigned t = m[kA] | (c_ ? 0x100u : 0u);
        c_ = (t & 1) != 0;
        m[kA] = static_cast<std::uint8_t>(t >> 1);
        return false;
    }
    case 0xD4: dpLogic(0); return false;   // ANID
    case 0xD5: dpLogic(1); return false;   // ORID
    case 0xD6: dpLogic(2); return false;   // TSID
    case 0xD7: compare(m.load(dp_), fetch()); return false;   // CPID
    case 0xD8: m[r_] = 0; return false;   // LEAVE
    case 0xDA: exchange(kA, kB); return false;   // EXAB
    case 0xDB: exchange(kA, p_); return false;   // EXAM
    case 0xDD: q_ = kIB; bus_.outB(m[kIB]); return false;   // OUTB
    case 0xDF: q_ = kControl; control(m[kControl]); return false;   // OUTC
    default:
        // No source documents an effect (16, 17, 2E, 36, 3C-3F, 5C, 5E,
        // 68, 6C-6E, 7B, CF, DC, DE): a NOP.
        return false;
    }
}

} // namespace c1403
