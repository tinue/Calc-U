#include "CpuRegisters.hpp"

#include <algorithm>

#include "../CPU/LH5801/LH5801.hpp"
#include "../CPU/SC7852/SC7852.hpp"

namespace debug {

namespace {

// The names are written as the CPU manuals write them, in upper case; a name
// asked for is looked up ignoring case.
std::string upperAscii(std::string name) {
    for (char& c : name)
        if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
    return name;
}

// Flag lookup shared by both families: "<flag>F" names a bit of the status
// register (see flagNames()); `name` is upper case.
int flagBit(CpuKind kind, const std::string& name) {
    if (name.size() < 2 || name.back() != 'F') return -1;
    const std::string flag = name.substr(0, name.size() - 1);
    const auto& names = flagNames(kind);
    for (size_t i = 0; i < names.size(); i++)
        if (!names[i].empty() && names[i] == flag) return int(i);
    return -1;
}

// The LH580x register set, from plain values -- used for the live CPU and
// for history frames alike.
struct LhValues {
    uint8_t a;
    uint16_t x, y, u, s, p;
    uint8_t t;
    bool pu, pv;
};

std::vector<Register> lhList(const LhValues& v) {
    return {
        {"A", v.a, 8},  {"X", v.x, 16}, {"Y", v.y, 16}, {"U", v.u, 16},
        {"S", v.s, 16}, {"P", v.p, 16}, {"T", v.t, 8, true},
        {"PU", v.pu ? 1u : 0u, 1}, {"PV", v.pv ? 1u : 0u, 1},
    };
}

struct ZValues {
    uint16_t af, bc, de, hl, ix, iy, sp, pc, af2, bc2, de2, hl2;
    uint8_t i, r, im;
    bool iff1, iff2;
};

std::vector<Register> zList(const ZValues& v) {
    return {
        {"AF", v.af, 16, true}, {"BC", v.bc, 16}, {"DE", v.de, 16}, {"HL", v.hl, 16},
        {"IX", v.ix, 16}, {"IY", v.iy, 16}, {"SP", v.sp, 16}, {"PC", v.pc, 16},
        {"AF'", v.af2, 16}, {"BC'", v.bc2, 16}, {"DE'", v.de2, 16}, {"HL'", v.hl2, 16},
        {"I", v.i, 8}, {"R", v.r, 8}, {"IM", v.im, 8},
        {"IFF1", v.iff1 ? 1u : 0u, 1}, {"IFF2", v.iff2 ? 1u : 0u, 1},
    };
}

std::string canonicalZ80(const std::string& raw) {
    std::string name = upperAscii(raw);
    // "AF2" is the expression-friendly spelling of "AF'"
    if (name.size() == 3 && name[2] == '2' && (name == "AF2" || name == "BC2" || name == "DE2" || name == "HL2"))
        name[2] = '\'';
    return name;
}

} // namespace

// ── LH580x ────────────────────────────────────────────────────────────────

std::vector<Register> lhRegisters(const LH5801& cpu) {
    std::vector<Register> list = lhList({cpu.a(), cpu.x(), cpu.y(), cpu.u(), cpu.sp(), cpu.pc(),
                                         cpu.statusReg(), cpu.pu(), cpu.pv()});
    list.push_back({"TM", cpu.timer(), 16});
    return list;
}

bool lhReadRegister(const LH5801& cpu, const std::string& raw, uint32_t* value) {
    const std::string name = upperAscii(raw);
    // Every name lhRegisters() lists, then the 8-bit halves.
    struct Getter { const char* name; uint32_t (*get)(const LH5801&); };
    static const Getter kGetters[] = {
        {"A", [](const LH5801& c) -> uint32_t { return c.a(); }},
        {"X", [](const LH5801& c) -> uint32_t { return c.x(); }},
        {"Y", [](const LH5801& c) -> uint32_t { return c.y(); }},
        {"U", [](const LH5801& c) -> uint32_t { return c.u(); }},
        {"S", [](const LH5801& c) -> uint32_t { return c.sp(); }},
        {"P", [](const LH5801& c) -> uint32_t { return c.pc(); }},
        {"T", [](const LH5801& c) -> uint32_t { return c.statusReg(); }},
        {"PU", [](const LH5801& c) -> uint32_t { return c.pu() ? 1u : 0u; }},
        {"PV", [](const LH5801& c) -> uint32_t { return c.pv() ? 1u : 0u; }},
        {"TM", [](const LH5801& c) -> uint32_t { return c.timer(); }},
        {"XL", [](const LH5801& c) -> uint32_t { return c.xl(); }},
        {"XH", [](const LH5801& c) -> uint32_t { return c.xh(); }},
        {"YL", [](const LH5801& c) -> uint32_t { return c.yl(); }},
        {"YH", [](const LH5801& c) -> uint32_t { return c.yh(); }},
        {"UL", [](const LH5801& c) -> uint32_t { return c.ul(); }},
        {"UH", [](const LH5801& c) -> uint32_t { return c.uh(); }},
    };
    for (const Getter& g : kGetters)
        if (name == g.name) { *value = g.get(cpu); return true; }
    const int bit = flagBit(CpuKind::LH5801, name);
    if (bit >= 0) { *value = (cpu.statusReg() >> bit) & 1u; return true; }
    return false;
}

bool lhWriteRegister(LH5801& cpu, const std::string& raw, uint32_t v) {
    const std::string name = upperAscii(raw);
    const uint8_t b = uint8_t(v);
    const uint16_t w = uint16_t(v);
    if (name == "A") cpu.setA(b);
    else if (name == "X") cpu.setX(w);
    else if (name == "Y") cpu.setY(w);
    else if (name == "U") cpu.setU(w);
    else if (name == "S") cpu.setSP(w);
    else if (name == "P") cpu.setPC(w);
    else if (name == "T") cpu.setStatusReg(b);
    else if (name == "PU") cpu.setPU(v != 0);
    else if (name == "PV") cpu.setPV(v != 0);
    else if (name == "TM") cpu.setTimer(uint16_t(v & 0x1FF));
    else if (name == "XL") cpu.setXL(b);
    else if (name == "XH") cpu.setXH(b);
    else if (name == "YL") cpu.setYL(b);
    else if (name == "YH") cpu.setYH(b);
    else if (name == "UL") cpu.setUL(b);
    else if (name == "UH") cpu.setUH(b);
    else {
        const int bit = flagBit(CpuKind::LH5801, name);
        if (bit < 0) return false;
        const uint8_t mask = uint8_t(1u << bit);
        cpu.setStatusReg(v ? uint8_t(cpu.statusReg() | mask) : uint8_t(cpu.statusReg() & ~mask));
    }
    return true;
}

HistoryEntry lhHistoryEntry(const LH5801HistoryFrame& f) {
    HistoryEntry e;
    e.pc = f.pc;
    e.len = f.len;
    std::copy(f.bytes, f.bytes + sizeof f.bytes, e.bytes);
    e.interrupt = f.interrupt;
    e.registers = lhList({f.a, f.x, f.y, f.u, f.s, f.pc, f.t, f.pu, f.pv});
    return e;
}

// ── Z-80 ──────────────────────────────────────────────────────────────────

std::vector<Register> z80Registers(const SC7852& cpu) {
    return zList({cpu.af(), cpu.bc(), cpu.de(), cpu.hl(), cpu.ix(), cpu.iy(), cpu.sp(), cpu.pc(),
                  cpu.af2(), cpu.bc2(), cpu.de2(), cpu.hl2(), cpu.i(), cpu.r(), cpu.im(), cpu.iff1(), cpu.iff2()});
}

bool z80ReadRegister(const SC7852& cpu, const std::string& raw, uint32_t* value) {
    const std::string name = upperAscii(raw);
    // Every name z80Registers() lists (the alternate set also as AF2..HL2),
    // then the 8-bit halves.
    struct Getter { const char* name; uint32_t (*get)(const SC7852&); };
    static const Getter kGetters[] = {
        {"AF", [](const SC7852& c) -> uint32_t { return c.af(); }},
        {"BC", [](const SC7852& c) -> uint32_t { return c.bc(); }},
        {"DE", [](const SC7852& c) -> uint32_t { return c.de(); }},
        {"HL", [](const SC7852& c) -> uint32_t { return c.hl(); }},
        {"IX", [](const SC7852& c) -> uint32_t { return c.ix(); }},
        {"IY", [](const SC7852& c) -> uint32_t { return c.iy(); }},
        {"SP", [](const SC7852& c) -> uint32_t { return c.sp(); }},
        {"PC", [](const SC7852& c) -> uint32_t { return c.pc(); }},
        {"AF'", [](const SC7852& c) -> uint32_t { return c.af2(); }},
        {"BC'", [](const SC7852& c) -> uint32_t { return c.bc2(); }},
        {"DE'", [](const SC7852& c) -> uint32_t { return c.de2(); }},
        {"HL'", [](const SC7852& c) -> uint32_t { return c.hl2(); }},
        {"AF2", [](const SC7852& c) -> uint32_t { return c.af2(); }},
        {"BC2", [](const SC7852& c) -> uint32_t { return c.bc2(); }},
        {"DE2", [](const SC7852& c) -> uint32_t { return c.de2(); }},
        {"HL2", [](const SC7852& c) -> uint32_t { return c.hl2(); }},
        {"I", [](const SC7852& c) -> uint32_t { return c.i(); }},
        {"R", [](const SC7852& c) -> uint32_t { return c.r(); }},
        {"IM", [](const SC7852& c) -> uint32_t { return c.im(); }},
        {"IFF1", [](const SC7852& c) -> uint32_t { return c.iff1() ? 1u : 0u; }},
        {"IFF2", [](const SC7852& c) -> uint32_t { return c.iff2() ? 1u : 0u; }},
        {"A", [](const SC7852& c) -> uint32_t { return c.af() >> 8; }},
        {"F", [](const SC7852& c) -> uint32_t { return c.af() & 0xFF; }},
        {"B", [](const SC7852& c) -> uint32_t { return c.bc() >> 8; }},
        {"C", [](const SC7852& c) -> uint32_t { return c.bc() & 0xFF; }},
        {"D", [](const SC7852& c) -> uint32_t { return c.de() >> 8; }},
        {"E", [](const SC7852& c) -> uint32_t { return c.de() & 0xFF; }},
        {"H", [](const SC7852& c) -> uint32_t { return c.hl() >> 8; }},
        {"L", [](const SC7852& c) -> uint32_t { return c.hl() & 0xFF; }},
        {"IXH", [](const SC7852& c) -> uint32_t { return c.ix() >> 8; }},
        {"IXL", [](const SC7852& c) -> uint32_t { return c.ix() & 0xFF; }},
        {"IYH", [](const SC7852& c) -> uint32_t { return c.iy() >> 8; }},
        {"IYL", [](const SC7852& c) -> uint32_t { return c.iy() & 0xFF; }},
    };
    for (const Getter& g : kGetters)
        if (name == g.name) { *value = g.get(cpu); return true; }
    const int bit = flagBit(CpuKind::Z80, name);
    if (bit >= 0) { *value = (cpu.f() >> bit) & 1u; return true; }
    return false;
}

bool z80WriteRegister(SC7852& cpu, const std::string& raw, uint32_t v) {
    const std::string name = canonicalZ80(raw);
    const uint16_t w = uint16_t(v);
    const uint8_t b = uint8_t(v);
    auto hi = [b](uint16_t pair) { return uint16_t((b << 8) | (pair & 0xFF)); };
    auto lo = [b](uint16_t pair) { return uint16_t((pair & 0xFF00) | b); };
    if (name == "AF") cpu.setAF(w);
    else if (name == "BC") cpu.setBC(w);
    else if (name == "DE") cpu.setDE(w);
    else if (name == "HL") cpu.setHL(w);
    else if (name == "IX") cpu.setIX(w);
    else if (name == "IY") cpu.setIY(w);
    else if (name == "SP") cpu.setSP(w);
    else if (name == "PC") cpu.setPC(w);
    else if (name == "AF'") cpu.setAF2(w);
    else if (name == "BC'") cpu.setBC2(w);
    else if (name == "DE'") cpu.setDE2(w);
    else if (name == "HL'") cpu.setHL2(w);
    else if (name == "I") cpu.setI(b);
    else if (name == "R") cpu.setR(b);
    else if (name == "IM") cpu.setIM(b);
    else if (name == "IFF1") cpu.setIFF1(v != 0);
    else if (name == "IFF2") cpu.setIFF2(v != 0);
    else if (name == "A") cpu.setAF(hi(cpu.af()));
    else if (name == "F") cpu.setAF(lo(cpu.af()));
    else if (name == "B") cpu.setBC(hi(cpu.bc()));
    else if (name == "C") cpu.setBC(lo(cpu.bc()));
    else if (name == "D") cpu.setDE(hi(cpu.de()));
    else if (name == "E") cpu.setDE(lo(cpu.de()));
    else if (name == "H") cpu.setHL(hi(cpu.hl()));
    else if (name == "L") cpu.setHL(lo(cpu.hl()));
    else if (name == "IXH") cpu.setIX(hi(cpu.ix()));
    else if (name == "IXL") cpu.setIX(lo(cpu.ix()));
    else if (name == "IYH") cpu.setIY(hi(cpu.iy()));
    else if (name == "IYL") cpu.setIY(lo(cpu.iy()));
    else {
        const int bit = flagBit(CpuKind::Z80, name);
        if (bit < 0) return false;
        const uint8_t mask = uint8_t(1u << bit);
        const uint8_t f = v ? uint8_t(cpu.f() | mask) : uint8_t(cpu.f() & ~mask);
        cpu.setAF(uint16_t((cpu.af() & 0xFF00) | f));
    }
    return true;
}

HistoryEntry z80HistoryEntry(const Z80HistoryFrame& f) {
    HistoryEntry e;
    e.pc = f.pc;
    e.len = f.len;
    std::copy(f.bytes, f.bytes + sizeof f.bytes, e.bytes);
    e.interrupt = f.interrupt;
    e.registers = zList({f.af, f.bc, f.de, f.hl, f.ix, f.iy, f.sp, f.pc, f.af2, f.bc2, f.de2, f.hl2,
                         f.i, f.r, f.im, f.iff1, f.iff2});
    return e;
}

// ── Shared types (were DebugTarget.cpp's) ─────────────────────────────────

bool statusFlags(const std::vector<Register>& regs, uint8_t* flags) {
    for (const Register& r : regs)
        if (r.status) {
            *flags = uint8_t(r.value);
            return true;
        }
    return false;
}

const std::vector<std::string>& flagNames(CpuKind kind) {
    static const std::vector<std::string> kLh = {"C", "IE", "Z", "V", "H"};
    static const std::vector<std::string> kZ80 = {"C", "N", "PV", "", "H", "", "Z", "S"};
    return kind == CpuKind::Z80 ? kZ80 : kLh;
}

} // namespace debug
