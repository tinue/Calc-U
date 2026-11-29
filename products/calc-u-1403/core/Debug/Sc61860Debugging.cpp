#include "Debug/Sc61860Debugging.hpp"

#include <algorithm>

#include "Board1403/Board1403.hpp"

using namespace calcu::machine;

namespace c1403 {

namespace {

// The registers in info() order; `cell` the internal RAM cell of an 8-bit
// one (X and Y: their low byte), -1 for the CPU's own.
struct Reg {
    const char* name;
    int bits;
    int cell;
};
constexpr Reg kRegs[] = {
    {"A", 8, Sc61860::kA}, {"B", 8, Sc61860::kB}, {"I", 8, Sc61860::kI},   {"J", 8, Sc61860::kJ},
    {"X", 16, Sc61860::kXL}, {"Y", 16, Sc61860::kYL}, {"K", 8, Sc61860::kK}, {"L", 8, Sc61860::kL},
    {"M", 8, Sc61860::kM}, {"N", 8, Sc61860::kN}, {"P", 7, -1}, {"Q", 7, -1}, {"R", 7, -1},
    {"DP", 16, -1}, {"PC", 16, -1}, {"C", 1, -1}, {"Z", 1, -1},
};
enum : std::size_t { kP = 10, kQ, kR, kDP, kPC, kC, kZ };

constexpr std::uint16_t kWindowFirst = 0x4000, kWindowEnd = 0x8000;
constexpr std::uint8_t kFirstLatch = 0x08;

std::string hex2(unsigned v) {
    static const char* digits = "0123456789ABCDEF";
    return {digits[(v >> 4) & 0x0F], digits[v & 0x0F]};
}

bool inWindow(std::uint64_t a) { return a >= kWindowFirst && a < kWindowEnd; }

} // namespace

Sc61860Debugging::Sc61860Debugging(Board1403& board) : board_(board) {
    info_.name = DebugTargetId{"SC61860"};
    for (const Reg& r : kRegs) info_.registers.push_back(RegisterInfo{r.name, r.bits, true});
    SpaceInfo memory;
    memory.name = "memory";
    memory.size = 0x10000;
    memory.banked = {BankWindow{kWindowFirst, Board1403::kBankSize, 4, 0, kFirstLatch}};   // banks by latch value
    SpaceInfo iram;
    iram.name = "iram";
    iram.size = kIramCells;
    info_.spaces = {memory, iram};
    info_.codeSpace = kMemory;
    info_.offers.watches = true;
    info_.offers.accessMarks = true;
    QualifierField bank{"bank", {}};
    for (unsigned b = 0; b < 4; ++b) bank.values.push_back(hex2(kFirstLatch + b));
    info_.offers.qualifier = {bank};
}

Sc61860Debugging::~Sc61860Debugging() { board_.cpu().setAccesses(nullptr); }

// ── Debugging ────────────────────────────────────────────────────────

void Sc61860Debugging::setChecks(const Checks& c) {
    checks_ = c;
    arm();
}

// The CPU reports its accesses only while they can hit a watch or the
// coverage marks them: the instructions run their direct path otherwise.
void Sc61860Debugging::arm() {
    const bool wanted = (checks_.watches && watched_) || checks_.accesses;
    board_.cpu().setAccesses(wanted ? static_cast<Sc61860Accesses*>(this) : nullptr);
}

std::optional<DebugStop> Sc61860Debugging::takeStop() {
    std::optional<DebugStop> s = std::move(stop_);
    stop_.reset();
    return s;
}

void Sc61860Debugging::passOnce(std::size_t) {
    const Sc61860& cpu = board_.cpu();
    pass_.reset();
    // A halted CPU has not reached its PC's instruction yet: no pass.
    if (!cpu.off() && !cpu.halted() && breakpoints_.test(cpu.pc())) pass_ = cpu.pc();
    hits_.clear();
    stop_.reset();
}

bool Sc61860Debugging::stopBefore() {
    const std::uint16_t pc = board_.cpu().pc();
    const bool passing = pass_ == pc;   // a pass is for the next instruction only
    pass_.reset();
    if (!checks_.breakpoints || passing || !breakpoints_.test(pc)) return false;
    DebugStop s;
    s.kind = DebugStop::Breakpoint;
    s.address = pc;
    stop_ = std::move(s);
    return true;
}

// The observer sees every instruction, the one that hit a watch too, so
// that a step or a profile counts it.
bool Sc61860Debugging::stopAfter(std::uint16_t address, std::optional<std::uint32_t> bank) {
    const std::uint16_t next = board_.cpu().pc();
    bool observed = false;
    if (checks_.observer) {
        InstructionEvent ev;
        ev.address = address;
        ev.nextAddress = next;
        ev.bank = bank;
        observed = checks_.observer->stopAfter(ev);
    }
    if (!hits_.empty()) {
        for (WatchHit& h : hits_) {
            h.pc = address;
            h.bank = bank;
        }
        DebugStop s;
        s.kind = DebugStop::Watch;
        s.address = hits_.front().address;
        s.hits = std::move(hits_);
        hits_.clear();
        stop_ = std::move(s);
        return true;
    }
    if (!observed) return false;
    DebugStop s;
    s.kind = DebugStop::Observer;
    s.address = next;
    stop_ = std::move(s);
    return true;
}

// Each access to the coverage's marks; and one hit per cell and kind in an
// instruction: a read with the value first read, a write with the value
// last written.
void Sc61860Debugging::access(Space space, std::uint16_t address, bool write, std::uint8_t value) {
    const bool iram = space == Space::Iram;
    if (checks_.accesses && (!iram || address < kIramCells)) {
        const std::size_t s = iram ? kIram : kMemory;
        checks_.accesses->accessed(0, s, address, bankAt(s, address), write);
    }
    if (!checks_.watches || !watched_) return;
    if (iram) {
        if (address >= kIramCells || !(write ? iramWrite_ : iramRead_).test(address)) return;
    } else if (!(write ? memoryWrite_ : memoryRead_).test(address)) {
        return;
    }
    const std::size_t s = iram ? kIram : kMemory;
    const auto known = std::find_if(hits_.begin(), hits_.end(), [&](const WatchHit& x) {
        return x.space == s && x.address == address && x.write == write;
    });
    if (known == hits_.end()) {
        WatchHit h;
        h.space = s;
        h.address = address;
        h.write = write;
        h.value = value;
        hits_.push_back(h);
    } else if (write) {
        known->value = value;
    }
}

// ── DebugTarget ──────────────────────────────────────────────────────

std::uint64_t Sc61860Debugging::nextAddress() const { return board_.cpu().pc(); }

std::uint64_t Sc61860Debugging::readRegister(std::size_t i) const {
    const Sc61860& c = board_.cpu();
    if (i >= std::size(kRegs)) return 0;
    const Reg& r = kRegs[i];
    if (r.cell >= 0) {
        const auto a = static_cast<std::uint8_t>(r.cell);
        return r.bits == 16 ? static_cast<std::uint64_t>(c.ram(a) | (c.ram(static_cast<std::uint8_t>(a + 1)) << 8)) : c.ram(a);
    }
    switch (i) {
    case kP: return c.p();
    case kQ: return c.q();
    case kR: return c.r();
    case kDP: return c.dp();
    case kPC: return c.pc();
    case kC: return c.carry() ? 1 : 0;
    case kZ: return c.zero() ? 1 : 0;
    default: return 0;
    }
}

bool Sc61860Debugging::writeRegister(std::size_t i, std::uint64_t v) {
    if (i >= std::size(kRegs) || (v >> kRegs[i].bits) != 0) return false;
    Sc61860& c = board_.cpu();
    const Reg& r = kRegs[i];
    if (r.cell >= 0) {
        const auto a = static_cast<std::uint8_t>(r.cell);
        c.setRam(a, static_cast<std::uint8_t>(v));
        if (r.bits == 16) c.setRam(static_cast<std::uint8_t>(a + 1), static_cast<std::uint8_t>(v >> 8));
        return true;
    }
    switch (i) {
    case kP: c.setP(static_cast<std::uint8_t>(v)); return true;
    case kQ: c.setQ(static_cast<std::uint8_t>(v)); return true;
    case kR: c.setR(static_cast<std::uint8_t>(v)); return true;
    case kDP: c.setDp(static_cast<std::uint16_t>(v)); return true;
    case kPC: c.setPc(static_cast<std::uint16_t>(v)); return true;
    case kC: c.setFlags(v != 0, c.zero()); return true;
    case kZ: c.setFlags(c.carry(), v != 0); return true;
    default: return false;
    }
}

CellRead Sc61860Debugging::peek(std::size_t space, std::uint64_t address, BankSelect bank) const {
    CellRead r;
    if (space == kIram) {
        if (address >= kIramCells) r.kind = CellRead::Unreadable;
        else r.value = board_.cpu().ram(static_cast<std::uint8_t>(address));
        return r;
    }
    if (space != kMemory || address > 0xFFFF || bank.vbank ||
        (bank.bank && (*bank.bank < kFirstLatch || *bank.bank > kFirstLatch + 3u))) {
        r.kind = CellRead::Unreadable;
        return r;
    }
    const auto a = static_cast<std::uint16_t>(address);
    if (a < Sc61860::kRomSize) {
        r.value = board_.cpu().rom(a);
    } else {
        std::optional<std::uint8_t> b;
        if (bank.bank && inWindow(a)) b = static_cast<std::uint8_t>(*bank.bank - kFirstLatch);
        r.value = board_.peek(a, b);
    }
    return r;
}

bool Sc61860Debugging::poke(std::size_t space, std::uint64_t address, std::uint64_t value, BankSelect) {
    if (value > 0xFF) return false;
    if (space == kIram) {
        if (address >= kIramCells) return false;
        board_.cpu().setRam(static_cast<std::uint8_t>(address), static_cast<std::uint8_t>(value));
        return true;
    }
    if (space != kMemory || address > 0xFFFF || !Board1403::writable(static_cast<std::uint16_t>(address))) return false;
    board_.write(static_cast<std::uint16_t>(address), static_cast<std::uint8_t>(value));
    return true;
}

std::uint8_t Sc61860Debugging::latchNow() const { return static_cast<std::uint8_t>(kFirstLatch | (board_.bankLatch() & 0x03)); }

std::string Sc61860Debugging::bankNow() const { return hex2(latchNow()); }

std::optional<std::uint32_t> Sc61860Debugging::bankAt(std::size_t space, std::uint64_t address) const {
    if (space != kMemory || !inWindow(address)) return std::nullopt;
    return latchNow();
}

std::vector<std::string> Sc61860Debugging::qualifierNow() const { return {bankNow()}; }

// The latch selects only what 4000-7FFF shows: elsewhere no bank holds.
bool Sc61860Debugging::qualifierMatches(const std::vector<std::string>& wanted, std::uint64_t address) const {
    if (wanted.empty() || wanted[0].empty()) return true;
    return inWindow(address) && wanted[0] == bankNow();
}

std::uint64_t Sc61860Debugging::retired() const { return board_.cpu().retired(); }

std::optional<std::uint64_t> Sc61860Debugging::cycles() const { return board_.cpu().cycles(); }

void Sc61860Debugging::setBreakpoints(std::vector<std::uint64_t> addresses) {
    breakpoints_.reset();
    for (std::uint64_t a : addresses)
        if (a <= 0xFFFF) breakpoints_.set(static_cast<std::size_t>(a));
}

bool Sc61860Debugging::setWatches(std::vector<WatchRange> ranges) {
    memoryRead_.reset();
    memoryWrite_.reset();
    iramRead_.reset();
    iramWrite_.reset();
    watched_ = false;
    for (const WatchRange& w : ranges) {
        const std::uint64_t size = w.space == kIram ? kIramCells : w.space == kMemory ? 0x10000 : 0;
        for (std::uint64_t a = w.first; a < w.first + w.count && a < size; ++a) {
            const auto i = static_cast<std::size_t>(a);
            if (w.space == kIram) {
                if (w.read) iramRead_.set(i);
                if (w.write) iramWrite_.set(i);
            } else {
                if (w.read) memoryRead_.set(i);
                if (w.write) memoryWrite_.set(i);
            }
            watched_ = watched_ || w.read || w.write;
        }
    }
    hits_.clear();
    arm();
    return true;
}

} // namespace c1403
