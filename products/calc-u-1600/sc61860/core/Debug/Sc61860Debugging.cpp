#include "Debug/Sc61860Debugging.hpp"

#include <algorithm>

#include "Board/Sc61860Board.hpp"
#include "Debug/Sc61860Code.hpp"
#include "debugger/TextFields.hpp"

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

// A bank as the harness writes numbers: the qualifier's values are what
// peek's bank=, the profile report and the watch log write.
std::string bankText(unsigned latch) { return calcu::debugger::hexOf(latch, 8); }

bool inWindow(std::uint64_t a) { return a >= kWindowFirst && a < kWindowEnd; }

} // namespace

Sc61860Debugging::Sc61860Debugging(Sc61860Board& board) : board_(board), banked_(board.banks() > 0) {
    info_.name = DebugTargetId{"SC61860"};
    for (const Reg& r : kRegs) info_.registers.push_back(RegisterInfo{r.name, r.bits, true});
    SpaceInfo memory;
    memory.name = "memory";
    memory.size = 0x10000;
    if (banked_)   // banks by latch value
        memory.banked = {BankWindow{kWindowFirst, Sc61860Board::kBankSize, static_cast<std::uint32_t>(board.banks()), 0,
                                    board.firstBankLatch()}};
    SpaceInfo iram;
    iram.name = "iram";
    iram.size = kIramCells;
    info_.spaces = {memory, iram};
    info_.codeSpace = kMemory;
    info_.offers.watches = true;
    info_.offers.accessMarks = true;
    info_.offers.decode = true;
    info_.offers.stepOverOut = true;
    info_.offers.history = kHistory;
    if (banked_) {
        QualifierField bank{"bank", {}};
        for (int b = 0; b < board.banks(); ++b) bank.values.push_back(bankText(board.firstBankLatch() + static_cast<unsigned>(b)));
        info_.offers.qualifier = {bank};
    }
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
    if (!checks_.breakpoints || passing || !breakpoints_.test(pc)) {
        record();
        return false;
    }
    DebugStop s;
    s.kind = DebugStop::Breakpoint;
    s.address = pc;
    stop_ = std::move(s);
    return true;
}

// The observer sees every instruction, the one that hit a watch too, so
// that a step or a profile counts it.
bool Sc61860Debugging::stopAfter(std::uint16_t address, std::optional<std::uint32_t> bank, std::uint64_t cycle) {
    const std::uint16_t next = board_.cpu().pc();
    switch (sc61860StepFlow(history_[newest_].code[0])) {   // stopBefore() kept the instruction
    case Flow::Call: ++depth_; break;
    case Flow::Return: --depth_; break;
    case Flow::CondReturn:   // the SC61860 has none
    case Flow::Jump:
    case Flow::Other: break;
    }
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
            h.cycle = cycle;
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
    const std::size_t s = space == Space::Iram ? kIram : kMemory;
    if (s == kIram && address >= kIramCells) return;
    if (checks_.accesses) checks_.accesses->accessed(0, s, address, bankAt(s, address), write);
    if (!checks_.watches || !watched_ || !watch_[s][write].test(address)) return;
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
        (bank.bank && (!banked_ || *bank.bank < board_.firstBankLatch() ||
                       *bank.bank >= board_.firstBankLatch() + static_cast<unsigned>(board_.banks())))) {
        r.kind = CellRead::Unreadable;
        return r;
    }
    const auto a = static_cast<std::uint16_t>(address);
    if (a < Sc61860::kRomSize) {
        r.value = board_.cpu().rom(a);
    } else {
        std::optional<std::uint8_t> b;
        if (bank.bank && inWindow(a)) b = static_cast<std::uint8_t>(*bank.bank - board_.firstBankLatch());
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
    if (space != kMemory || address > 0xFFFF || !board_.writable(static_cast<std::uint16_t>(address))) return false;
    board_.write(static_cast<std::uint16_t>(address), static_cast<std::uint8_t>(value));
    return true;
}

// The internal RAM and the board's RAM are memory; the display and the
// latches the board writes are devices; the rest (ROM, open bus) is fixed.
calcu::machine::CellKind Sc61860Debugging::cellKind(std::size_t space, std::uint64_t address, BankSelect) const {
    using calcu::machine::CellKind;
    if (space == kIram) return address < kIramCells ? CellKind::Memory : CellKind::Fixed;
    if (space != kMemory || address > 0xFFFF) return CellKind::Fixed;
    const auto a = static_cast<std::uint16_t>(address);
    if (!board_.writable(a)) return CellKind::Fixed;
    return board_.ram(a) ? CellKind::Memory : CellKind::Device;
}

std::uint8_t Sc61860Debugging::latchNow() const {
    const std::uint8_t first = board_.firstBankLatch();
    return static_cast<std::uint8_t>(first + ((board_.bankLatch() - first) & (board_.banks() - 1)));
}

std::string Sc61860Debugging::bankNow() const { return bankText(latchNow()); }

std::optional<std::uint32_t> Sc61860Debugging::bankAt(std::size_t space, std::uint64_t address) const {
    if (!banked_ || space != kMemory || !inWindow(address)) return std::nullopt;
    return latchNow();
}

std::uint8_t Sc61860Debugging::codeAt(std::uint16_t a) const {
    return a < Sc61860::kRomSize ? board_.cpu().rom(a) : board_.peek(a);
}

void Sc61860Debugging::record() {
    const Sc61860& c = board_.cpu();
    newest_ = (newest_ + 1) % kHistory;
    kept_ = std::min(kept_ + 1, kHistory);
    Ran& e = history_[newest_];
    e.pc = c.pc();
    e.dp = c.dp();
    for (std::size_t i = 0; i < e.cells.size(); ++i) e.cells[i] = c.ram(static_cast<std::uint8_t>(i));
    e.p = c.p();
    e.q = c.q();
    e.r = c.r();
    e.c = c.carry();
    e.z = c.zero();
    e.code[0] = codeAt(e.pc);
    e.length = std::min<std::uint8_t>(sc61860Cells(e.code[0]), static_cast<std::uint8_t>(e.code.size()));
    for (std::uint8_t i = 1; i < e.length; ++i) e.code[i] = codeAt(static_cast<std::uint16_t>(e.pc + i));
}

std::vector<HistoryEntry> Sc61860Debugging::history(std::size_t count) const {
    std::vector<HistoryEntry> out;
    for (std::size_t age = 0; age < std::min(count, kept_); ++age) {
        const Ran& e = history_[(newest_ + kHistory - age) % kHistory];
        HistoryEntry h;
        h.address = e.pc;
        for (const Reg& r : kRegs) {
            if (r.cell >= 0) {
                const auto a = static_cast<std::size_t>(r.cell);
                h.registers.push_back(r.bits == 16 ? static_cast<std::uint64_t>(e.cells[a] | e.cells[a + 1] << 8)
                                                   : e.cells[a]);
            }
        }
        h.registers.insert(h.registers.end(), {e.p, e.q, e.r, e.dp, e.pc, e.c ? 1u : 0u, e.z ? 1u : 0u});
        h.code.assign(e.code.begin(), e.code.begin() + e.length);
        if (auto d = decodeWith(e.pc, DecodeInput{&h.code, {}})) h.text = d->text;
        out.push_back(std::move(h));
    }
    return out;
}

std::optional<Decoded> Sc61860Debugging::decode(std::uint64_t address) const { return decodeWith(address, {}); }

// Without cells given, the code space as the CPU fetches it now; with them,
// those cells from the address on and nothing before or past them.
std::optional<Decoded> Sc61860Debugging::decodeWith(std::uint64_t address, const DecodeInput& in) const {
    if (address > 0xFFFF) return std::nullopt;
    const auto at = static_cast<std::uint16_t>(address);
    Sc61860Cell fetch;
    if (in.code) {
        const std::vector<std::uint64_t>& code = *in.code;
        fetch = [&code, at](std::uint16_t a) -> std::optional<std::uint8_t> {
            const std::uint16_t i = static_cast<std::uint16_t>(a - at);
            if (i >= code.size()) return std::nullopt;
            return static_cast<std::uint8_t>(code[i]);
        };
    } else {
        fetch = [this](std::uint16_t a) -> std::optional<std::uint8_t> { return codeAt(a); };
    }
    return decodeSc61860Code(at, fetch, in.name);
}

Flow Sc61860Debugging::flowAt(std::uint64_t address) const {
    if (address > 0xFFFF) return Flow::Other;
    return sc61860StepFlow(codeAt(static_cast<std::uint16_t>(address)));
}

// The four-bank ROMs, the PC-1403's and the PC-1460's, pass control between
// their banks in code that does nothing else, at the same addresses
// (PC-1403-ROM disasm/pc1403h and disasm/pc1460, the ROMs as Models1403 checks
// them): the internal ROM's far calls, far jumps and fixed entry table
// (1D36-1FCF), the JP 40jj they build at BANK_JP (FF8C-FF8E), and each
// bank's jump vectors and far-call stubs (4000-40FF; the first bank to 420B).
bool Sc61860Debugging::passThrough(std::uint64_t address) const {
    if (board_.banks() != 4) return false;
    if (address >= 0x1D36 && address <= 0x1FCF) return true;
    if (address >= 0xFF8C && address <= 0xFF8E) return true;
    if (!inWindow(address)) return false;
    return address <= (latchNow() == board_.firstBankLatch() ? 0x420B : 0x40FF);
}

std::vector<std::string> Sc61860Debugging::qualifierNow() const {
    if (!banked_) return {};
    return {bankNow()};
}

// The latch selects only what 4000-7FFF shows: elsewhere no bank holds.
bool Sc61860Debugging::qualifierMatches(const std::vector<std::string>& wanted, std::uint64_t address) const {
    if (wanted.empty() || wanted[0].empty()) return true;
    return banked_ && inWindow(address) && wanted[0] == bankNow();
}

std::uint64_t Sc61860Debugging::retired() const { return board_.cpu().retired(); }

void Sc61860Debugging::setBreakpoints(std::vector<std::uint64_t> addresses) {
    breakpoints_.reset();
    for (std::uint64_t a : addresses)
        if (a <= 0xFFFF) breakpoints_.set(static_cast<std::size_t>(a));
}

bool Sc61860Debugging::setWatches(std::vector<WatchRange> ranges) {
    for (auto& kinds : watch_)
        for (auto& cells : kinds) cells.reset();
    watched_ = false;
    for (const WatchRange& w : ranges) {
        const std::uint64_t size = w.space == kIram ? kIramCells : w.space == kMemory ? 0x10000 : 0;
        for (std::uint64_t a = w.first; a < w.first + w.count && a < size; ++a) {
            if (w.read) watch_[w.space][0].set(static_cast<std::size_t>(a));
            if (w.write) watch_[w.space][1].set(static_cast<std::size_t>(a));
            watched_ = watched_ || w.read || w.write;
        }
    }
    hits_.clear();
    arm();
    return true;
}

} // namespace c1403
