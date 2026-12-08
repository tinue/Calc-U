#include "SharpDebugging.hpp"

#include <algorithm>
#include <cstdlib>

#include "../PC1500/PC1500Machine.hpp"
#include "../PC1600/PC1600Machine.hpp"
#include "AttachKeys.hpp"
#include "Disasm/Disassembly.hpp"
#include "PC1600BankNames.hpp"
#include "debugger/TextFields.hpp"

namespace sharp {

using calcu::machine::BankSelect;
using calcu::machine::CellRead;
using calcu::machine::Ticks;

namespace {

disasm::Decoded decodeAs(debug::CpuKind kind, std::uint16_t addr, const disasm::FetchFn& fetch,
                         const disasm::SymbolFn& symbols) {
    const sharpdx::Cpu cpu = kind == debug::CpuKind::Z80      ? sharpdx::Cpu::Z80u
                             : kind == debug::CpuKind::LH5803 ? sharpdx::Cpu::Lh5803
                                                              : sharpdx::Cpu::Lh5801;
    return disasm::decode(cpu, addr, fetch, symbols);
}

std::vector<std::string> values(int n) {
    std::vector<std::string> v;
    for (int i = 0; i < n; ++i) v.push_back(std::to_string(i));
    return v;
}

calcu::machine::SpaceInfo space(const char* name, bool written = false, std::vector<calcu::machine::BankWindow> banked = {},
                                std::uint64_t size = 0x10000) {
    calcu::machine::SpaceInfo s;
    s.name = name;
    s.cellBits = 8;
    s.size = size;
    s.writtenView = written;
    s.banked = std::move(banked);
    return s;
}

// The LH580x's spaces and qualifier: ME0 and ME1 banked by PU and PV.
std::vector<calcu::machine::SpaceInfo> lhSpaces() {
    const std::vector<calcu::machine::BankWindow> pupv{{0, 0x10000, 4, 0}};
    return {space("me0", false, pupv), space("me1", false, pupv), space("me1-written", true)};
}
std::vector<calcu::machine::QualifierField> lhQualifier() {
    return {{"me", values(2)}, {"pu", values(2)}, {"pv", values(2)}};
}

int fieldOf(const std::vector<std::string>& v, std::size_t i) {
    if (i >= v.size() || v[i].empty()) return -1;
    return std::atoi(v[i].c_str());
}

} // namespace

// ── SharpDebugTarget ─────────────────────────────────────────────────────

SharpDebugTarget::SharpDebugTarget(SharpDebugging& owner, std::size_t index, std::string name,
                                   std::unique_ptr<debug::CpuView> view, std::vector<calcu::machine::SpaceInfo> spaces,
                                   std::vector<calcu::machine::QualifierField> qualifier)
    : m_owner(owner), m_index(index), m_view(std::move(view)) {
    m_info.name = calcu::machine::DebugTargetId{std::move(name)};
    for (const debug::Register& r : m_view->registers())
        m_info.registers.push_back({r.name, r.bits, true, r.status ? debug::flagNames(kind()) : std::vector<std::string>{}});
    m_info.label = m_view->name();
    m_info.bigEndian = kind() != debug::CpuKind::Z80;   // the LH580x's words are high byte first
    m_info.spaces = std::move(spaces);
    m_info.codeSpace = 0;
    m_info.offers.watches = true;
    m_info.offers.stepOverOut = true;
    m_info.offers.decode = true;
    m_info.offers.history = 32;
    m_info.offers.qualifier = std::move(qualifier);
}

SharpDebugTarget::~SharpDebugTarget() = default;

std::uint64_t SharpDebugTarget::readRegister(std::size_t i) const {
    const std::vector<debug::Register> regs = m_view->registers();
    return i < regs.size() ? regs[i].value : 0;
}

bool SharpDebugTarget::writeRegister(std::size_t i, std::uint64_t value) {
    if (i >= m_info.registers.size()) return false;
    const int bits = m_info.registers[i].bits;
    if (bits < 64 && value >= (std::uint64_t{1} << bits)) return false;
    return m_view->writeRegister(m_info.registers[i].name, static_cast<std::uint32_t>(value));
}

CellRead SharpDebugTarget::peek(std::size_t space, std::uint64_t address, BankSelect bank) const {
    if (space >= m_info.spaces.size() || address >= m_info.spaces[space].size) return CellRead{CellRead::Unreadable, 0};
    return m_owner.peekCell(m_index, space, address, bank);
}

bool SharpDebugTarget::poke(std::size_t space, std::uint64_t address, std::uint64_t value, BankSelect bank) {
    if (space >= m_info.spaces.size() || address >= m_info.spaces[space].size || value > 0xFF) return false;
    return m_owner.pokeCell(m_index, space, address, static_cast<std::uint8_t>(value), bank);
}

calcu::machine::CellKind SharpDebugTarget::cellKind(std::size_t space, std::uint64_t address, BankSelect bank) const {
    if (space >= m_info.spaces.size() || address >= m_info.spaces[space].size) return calcu::machine::CellKind::Fixed;
    return m_owner.cellKindOf(m_index, space, address, bank);
}

bool SharpDebugTarget::peekByte(debug::Space space, std::uint16_t address, std::uint8_t* value) const {
    const CellRead c = m_owner.peekCell(m_index, space == debug::kSpaceME1 ? 1 : 0, address, {});
    if (c.kind != CellRead::Value) return false;
    *value = static_cast<std::uint8_t>(c.value);
    return true;
}

bool SharpDebugTarget::pokeByte(debug::Space space, std::uint16_t address, std::uint8_t value) {
    return m_owner.pokeCell(m_index, space == debug::kSpaceME1 ? 1 : 0, address, value, {});
}

std::vector<calcu::machine::HistoryEntry> SharpDebugTarget::history(std::size_t count) const {
    std::vector<calcu::machine::HistoryEntry> out;
    const std::size_t n = std::min<std::size_t>(count, m_view->historySize());
    for (std::size_t age = 0; age < n; ++age) {
        const debug::HistoryEntry h = m_view->history(static_cast<std::uint32_t>(age));
        calcu::machine::HistoryEntry e;
        e.address = h.pc;
        for (const debug::Register& r : h.registers) e.registers.push_back(r.value);
        e.interrupt = h.interrupt;
        e.code.assign(h.bytes, h.bytes + h.len);
        if (h.interrupt || h.len == 0) e.text = "(interrupt)";
        else e.text = decodeEntry(h).text;
        out.push_back(std::move(e));
    }
    return out;
}

std::optional<calcu::machine::Decoded> SharpDebugTarget::decode(std::uint64_t address) const {
    if (address > 0xFFFF) return std::nullopt;
    const disasm::Decoded d = decodeAt(static_cast<std::uint16_t>(address));
    return calcu::machine::Decoded{d.text, d.len};
}

std::optional<calcu::machine::Decoded> SharpDebugTarget::decodeWith(std::uint64_t address,
                                                                const calcu::machine::DecodeInput& in) const {
    if (address > 0xFFFF) return std::nullopt;
    disasm::SymbolFn symbols;
    if (in.name) symbols = [&in](std::uint16_t a) { return in.name(a); };
    const auto at = static_cast<std::uint16_t>(address);
    if (!in.code) {
        const disasm::Decoded d = decodeAt(at, symbols);
        return calcu::machine::Decoded{d.text, d.len};
    }
    // The cells as they ran: a cell past them reads 0.
    const std::vector<std::uint64_t>& code = *in.code;
    auto fetch = [&code, at](std::uint16_t a) -> std::uint8_t {
        const std::uint16_t i = std::uint16_t(a - at);
        return i < code.size() ? static_cast<std::uint8_t>(code[i]) : 0;
    };
    const disasm::Decoded d = decodeAs(kind(), at, fetch, symbols);
    return calcu::machine::Decoded{d.text, d.len};
}

bool SharpDebugTarget::readRegisterNamed(std::string_view name, std::uint64_t* value) const {
    std::uint32_t v = 0;
    if (!m_view->readRegister(std::string(name), &v)) return false;
    *value = v;
    return true;
}

bool SharpDebugTarget::writeRegisterNamed(std::string_view name, std::uint64_t value) {
    return m_view->writeRegister(std::string(name), static_cast<std::uint32_t>(value));
}

std::vector<calcu::machine::NamedValue> SharpDebugTarget::memoryState() const {
    std::vector<calcu::machine::NamedValue> out;
    for (const debug::BankField& b : bankState()) out.push_back({b.name, b.value});
    return out;
}

disasm::Decoded SharpDebugTarget::decodeAt(std::uint16_t address, const disasm::SymbolFn& symbols) const {
    auto fetch = [this](std::uint16_t a) -> std::uint8_t {
        std::uint8_t v = 0xFF;
        peekByte(debug::kSpaceMain, a, &v);   // code is fetched from ME0 / the Z-80's memory
        return v;
    };
    return decodeAs(kind(), address, fetch, symbols);
}

disasm::Decoded SharpDebugTarget::decodeEntry(const debug::HistoryEntry& entry, const disasm::SymbolFn& symbols) const {
    auto fetch = [&entry](std::uint16_t a) -> std::uint8_t {
        const std::uint16_t i = std::uint16_t(a - entry.pc);
        return i < entry.len ? entry.bytes[i] : 0;
    };
    return decodeAs(kind(), entry.pc, fetch, symbols);
}

calcu::machine::Flow SharpDebugTarget::flowAt(std::uint64_t address) const {
    if (address > 0xFFFF) return calcu::machine::Flow::Other;
    switch (decodeAt(static_cast<std::uint16_t>(address)).flow) {
    case disasm::Flow::Call:
    case disasm::Flow::CondCall:
    case disasm::Flow::Vector: return calcu::machine::Flow::Call;
    case disasm::Flow::Return: return calcu::machine::Flow::Return;
    case disasm::Flow::CondReturn: return calcu::machine::Flow::CondReturn;
    case disasm::Flow::Jump: return calcu::machine::Flow::Jump;
    default: return calcu::machine::Flow::Other;
    }
}

int SharpDebugTarget::bankAt(std::uint16_t address) const { return m_owner.bankAt(m_index, address); }

std::string SharpDebugTarget::bankName(std::uint16_t address) const { return m_owner.bankName(m_index, address); }

std::vector<debug::BankField> SharpDebugTarget::bankState() const { return m_owner.bankState(m_index); }

std::optional<std::uint32_t> SharpDebugTarget::bankAt(std::size_t space, std::uint64_t address) const {
    if (kind() != debug::CpuKind::Z80 || space != 0 || address > 0xFFFF) return std::nullopt;
    return static_cast<std::uint32_t>(bankAt(static_cast<std::uint16_t>(address)));
}

std::vector<std::string> SharpDebugTarget::qualifierNow() const {
    if (kind() == debug::CpuKind::Z80) return {bankName(m_view->pc())};
    return {"0", m_view->pu() ? "1" : "0", m_view->pv() ? "1" : "0"};   // code runs from ME0
}

// The Z-80's field is its page bank at the address as bankName() writes it
// (page B's bank 3 is 3a or 3b; vertical banks are not part of it); the
// LH580x's are ME (code runs from ME0 only), PU and PV.
bool SharpDebugTarget::qualifierMatches(const std::vector<std::string>& wanted, std::uint64_t address) const {
    if (kind() == debug::CpuKind::Z80)
        return wanted.empty() || wanted[0].empty() || (address <= 0xFFFF && wanted[0] == bankName(static_cast<std::uint16_t>(address)));
    const int me = fieldOf(wanted, 0), pu = fieldOf(wanted, 1), pv = fieldOf(wanted, 2);
    if (me == 1) return false;
    if (pu >= 0 && m_view->pu() != (pu != 0)) return false;
    if (pv >= 0 && m_view->pv() != (pv != 0)) return false;
    return true;
}

std::string SharpDebugTarget::qualifierRefused(const std::vector<std::string>& wanted, std::uint64_t address) const {
    if (kind() != debug::CpuKind::Z80 || wanted.empty() || wanted[0].empty() || address > 0xFFFF) return {};
    return m_owner.bankRefused(m_index, wanted[0], static_cast<std::uint16_t>(address));
}

// The Z-80's by its page bank (the default); the LH580x's: me=1 the space
// ME1, pu= and pv= the PU/PV a poke sets (bank = PU * 2 + PV), the one not
// given as the CPU has it now.
std::optional<calcu::machine::WriteSelect> SharpDebugTarget::writeSelect(const std::vector<std::string>& wanted,
                                                                         std::uint64_t address) const {
    if (kind() == debug::CpuKind::Z80) return DebugTarget::writeSelect(wanted, address);
    const int me = fieldOf(wanted, 0), pu = fieldOf(wanted, 1), pv = fieldOf(wanted, 2);
    calcu::machine::WriteSelect w;
    w.space = me == 1 ? 1 : 0;
    if (pu >= 0 || pv >= 0) {
        const bool u = pu >= 0 ? pu != 0 : m_view->pu();
        const bool v = pv >= 0 ? pv != 0 : m_view->pv();
        w.bank.bank = (u ? 2u : 0u) + (v ? 1u : 0u);
    }
    return w;
}

void SharpDebugTarget::setBreakpoints(std::vector<std::uint64_t> addresses) {
    m_breakpoints.clear();
    for (std::uint64_t a : addresses)
        if (a <= 0xFFFF) m_breakpoints.push_back(static_cast<std::uint16_t>(a));
    std::sort(m_breakpoints.begin(), m_breakpoints.end());
    m_breakpoints.erase(std::unique(m_breakpoints.begin(), m_breakpoints.end()), m_breakpoints.end());
    m_view->setBreakpoints(m_breakpoints);
}

bool SharpDebugTarget::setWatches(std::vector<calcu::machine::WatchRange> ranges) {
    m_watches.clear();
    for (const auto& r : ranges) {
        // The CPUs watch ME0 / the Z-80's memory and ME1; the Z-80's I/O
        // ports and the written views have no watch.
        if (r.space > 1 || (kind() == debug::CpuKind::Z80 && r.space != 0) || r.count == 0) continue;
        calcu::debugger::WatchSet::Watch w;
        w.lo = static_cast<std::uint16_t>(r.first);
        w.hi = static_cast<std::uint16_t>(std::min<std::uint64_t>(r.first + r.count - 1, 0xFFFF));
        w.space = static_cast<std::uint8_t>(r.space);
        w.read = r.read;
        w.write = r.write;
        m_watches.add(w);
    }
    return true;
}

// ── SharpDebugging ───────────────────────────────────────────────────────

SharpDebugging::~SharpDebugging() = default;

void SharpDebugging::addTarget(std::string name, std::unique_ptr<debug::CpuView> view,
                               std::vector<calcu::machine::SpaceInfo> spaces,
                               std::vector<calcu::machine::QualifierField> qualifier) {
    m_targets.push_back(std::make_unique<SharpDebugTarget>(*this, m_targets.size(), std::move(name), std::move(view),
                                                           std::move(spaces), std::move(qualifier)));
}

void SharpDebugging::detachAll() {
    for (std::size_t i = 0; i < m_targets.size(); ++i) {
        attachWatchSet(i, nullptr);
        m_targets[i]->view().setBreakpoints({});
        m_targets[i]->view().enableBreakpoints(false);
    }
}

void SharpDebugging::setChecks(const calcu::machine::Checks& c) {
    m_checks = c;
    armChecks();
}

// While an operation runs the library leaves breakpoints and watches off
// (G1): the CPUs check them only while the Checks say so.
void SharpDebugging::armChecks() {
    for (std::size_t i = 0; i < m_targets.size(); ++i) {
        SharpDebugTarget& t = *m_targets[i];
        t.view().enableBreakpoints(m_checks.breakpoints && !t.breakpoints().empty());
        attachWatchSet(i, m_checks.watches && !t.watchSet().empty() ? &t.watchSet() : nullptr);
    }
}

std::optional<calcu::machine::DebugStop> SharpDebugging::takeStop() {
    std::optional<calcu::machine::DebugStop> s = std::move(m_stop);
    m_stop.reset();
    return s;
}

bool SharpDebugging::setExecutionSink(calcu::machine::ExecutionSink* s) {
    for (std::size_t i = 0; i < m_targets.size() && i < 2; ++i) m_feeds[i].set(s, i);
    m_feeding = s != nullptr;
    return true;
}

void SharpDebugging::latch(const ::DebugStop& core, const Z80BankPorts* before) {
    if (core.kind == ::DebugStop::None || core.cpu == 0) return;
    const std::size_t t = std::min<std::size_t>(core.cpu - 1u, m_targets.size() - 1);
    SharpDebugTarget& target = *m_targets[t];
    calcu::machine::DebugStop s;
    s.target = t;
    if (core.kind == ::DebugStop::Breakpoint) {
        s.kind = calcu::machine::DebugStop::Breakpoint;
        s.address = target.pc();
    } else {
        if (!target.watchSet().hitPending()) return;
        const calcu::debugger::WatchSet::Hit h = target.watchSet().consumeHit();
        s.kind = calcu::machine::DebugStop::Watch;
        s.address = h.addr;
        // The core stops right after the instruction that hit: the newest
        // history entry is its own. Its bank is the one now where no bank
        // selects from before it are given: the only Z-80 instructions that
        // both make a data access and write a port, OUTI and OUTD (and
        // their repeats), would name the bank they switched to.
        const std::uint16_t pc = target.historyEntry(0).pc;
        const CodeBank b = codeBank(t, pc, before ? *before : z80Banks());
        s.hits.push_back(calcu::machine::WatchHit{h.space, h.addr, h.write, h.value, pc, b.bank, b.vbank, {}});
    }
    m_stop = std::move(s);
}

// Only the target about to run passes the breakpoint it stands on; a
// pass another target had is dropped.
void SharpDebugging::passOnce(std::size_t target) {
    for (std::size_t i = 0; i < m_targets.size(); ++i) {
        SharpDebugTarget& t = *m_targets[i];
        const auto& list = t.breakpoints();
        if (i == target && !t.halted() && std::binary_search(list.begin(), list.end(), t.pc()))
            t.view().resumePastBreakpoint();
        else
            t.view().clearBreakpointSkip();
        if (t.watchSet().hitPending()) t.watchSet().consumeHit();
    }
    consumeCoreStop();   // a stop latched but never reported is stale now
    m_stop.reset();
}

Ticks SharpDebugging::run(Ticks ticks) {
    m_stop.reset();
    if (!m_checks.observer && !m_feeding) {
        // Breakpoints and watches: the core runs on its own path and ends the
        // advance at the latched stop.
        const Ticks r = runCore(ticks);
        latch(consumeCoreStop());
        return r;
    }
    // The observer and the sink: one machine step at a time, each
    // instruction fed and the observer called after it with the target
    // that carried it out. The bank selects are taken before the step: the
    // instruction may switch them.
    const std::uint64_t start = elapsed();
    while (elapsed() - start < ticks) {
        std::uint64_t before[2] = {0, 0};   // a Sharp machine has at most two CPUs
        for (std::size_t i = 0; i < m_targets.size() && i < 2; ++i) before[i] = m_targets[i]->retired();
        const std::uint64_t at = elapsed();
        const Z80BankPorts banks = z80Banks();
        stepCore();
        latch(consumeCoreStop(), &banks);
        bool ran = false;
        for (std::size_t i = 0; i < m_targets.size() && i < 2; ++i) {
            if (m_targets[i]->retired() == before[i]) continue;
            ran = true;
            const debug::HistoryEntry h = m_targets[i]->historyEntry(0);
            const CodeBank b = codeBank(i, h.pc, banks);
            // The instruction that hit a watch counts too; an interrupt's
            // entry is no instruction.
            if (m_feeds[i] && !h.interrupt) m_feeds[i].ran(h.pc, b.bank, b.vbank);
            if (!m_checks.observer || m_stop) continue;
            calcu::machine::InstructionEvent ev;
            ev.target = i;
            ev.address = h.pc;
            ev.nextAddress = m_targets[i]->pc();
            ev.bank = b.bank;
            ev.vbank = b.vbank;
            if (m_checks.observer->stopAfter(ev)) {
                calcu::machine::DebugStop s;
                s.kind = calcu::machine::DebugStop::Observer;
                s.target = i;
                s.address = ev.nextAddress;
                m_stop = std::move(s);
                break;
            }
        }
        if (m_stop) break;
        if (!ran && elapsed() == at) break;   // a machine that does not move
    }
    return elapsed() - start;
}

// ── PC-1500, PC-1500A ────────────────────────────────────────────────────

namespace {

class PC1500Debugging final : public SharpDebugging {
public:
    explicit PC1500Debugging(PC1500Machine& m) : m_machine(m) {
        // PU/PV select memory banks; the bus must see an edited value at once.
        addTarget("LH5801",
                  std::make_unique<debug::LhCpuView>(m.cpu(), debug::CpuKind::LH5801, "LH5801",
                                                     [&m](bool pu, bool pv) { m.memory().updatePUPV(pu, pv); }),
                  lhSpaces(), lhQualifier());
    }
    ~PC1500Debugging() override { detachAll(); }

    CellRead peekCell(std::size_t, std::size_t space, std::uint64_t address, BankSelect bank) const override {
        const auto a = static_cast<std::uint16_t>(address);
        if (space == 2) {
            const int w = m_machine.cpu().me1Written(a);
            return w < 0 ? CellRead{CellRead::NoneWritten, 0} : CellRead{CellRead::Value, std::uint64_t(w)};
        }
        Banked b(m_machine, bank);
        if (space == 0) return CellRead{CellRead::Value, m_machine.memory().peek(a)};
        bool readable = false;
        const std::uint8_t v = m_machine.memory().debugPeekME1(a, &readable);
        return readable ? CellRead{CellRead::Value, v} : CellRead{CellRead::Unreadable, 0};
    }
    bool pokeCell(std::size_t, std::size_t space, std::uint64_t address, std::uint8_t value, BankSelect bank) override {
        if (space == 2) return false;   // the written view is what the CPU wrote
        Banked b(m_machine, bank);
        // ME1 is I/O: a real store, with its effects, as the CPU's.
        if (space == 1) {
            m_machine.cpu().debugStoreME1(static_cast<std::uint16_t>(address), value);
            return true;
        }
        return m_machine.memory().poke(static_cast<std::uint16_t>(address), value);
    }
    // ME0 by the memory's decode under the bank; ME1 is I/O.
    calcu::machine::CellKind cellKindOf(std::size_t, std::size_t space, std::uint64_t address, BankSelect bank) const override {
        using calcu::machine::CellKind;
        if (space == 1) return CellKind::Device;
        if (space != 0) return CellKind::Fixed;
        Banked b(m_machine, bank);
        switch (m_machine.memory().debugCellME0(static_cast<std::uint16_t>(address))) {
        case PC1500Memory::DebugCell::Memory: return CellKind::Memory;
        case PC1500Memory::DebugCell::Device: return CellKind::Device;
        case PC1500Memory::DebugCell::Fixed: break;
        }
        return CellKind::Fixed;
    }
    int bankAt(std::size_t, std::uint16_t) const override { return -1; }
    std::string bankName(std::size_t, std::uint16_t) const override { return {}; }
    std::vector<debug::BankField> bankState(std::size_t) const override {
        return {{"PU", m_machine.cpu().pu() ? "1" : "0"}, {"PV", m_machine.cpu().pv() ? "1" : "0"}};
    }

protected:
    std::size_t busOwner() const override { return 0; }
    Ticks runCore(Ticks n) override { return m_machine.runCycles(n); }
    void stepCore() override { m_machine.step(); }
    std::uint64_t elapsed() const override { return m_machine.elapsedCycles(); }
    ::DebugStop consumeCoreStop() override { return m_machine.consumeDebugStop(); }
    void attachWatchSet(std::size_t, calcu::debugger::WatchSet* w) override { m_machine.setWatches(1, w); }

private:
    // The PU/PV of a bank= for one access, put back after it (bank = PU * 2 + PV).
    struct Banked {
        PC1500Machine& m;
        bool set = false;
        Banked(PC1500Machine& machine, BankSelect b) : m(machine) {
            if (!b.bank) return;
            set = true;
            m.memory().updatePUPV((*b.bank & 2) != 0, (*b.bank & 1) != 0);
        }
        ~Banked() {
            if (set) m.memory().updatePUPV(m.cpu().pu(), m.cpu().pv());
        }
    };
    PC1500Machine& m_machine;
};

// ── PC-1600 ──────────────────────────────────────────────────────────────

class PC1600Debugging final : public SharpDebugging {
public:
    static constexpr std::size_t kZ80 = 0, kLh5803 = 1;

    explicit PC1600Debugging(PC1600Machine& m) : m_machine(m) {
        // The Z-80's memory by the page banks of port 31H; page B's bank 3
        // by its two ROM halves (kPc1600PageBHalves); page C also by the
        // vertical bank of a module in Slot 2 (port 28H).
        std::vector<calcu::machine::BankWindow> pages{{0x0000, 0x4000, 2, 0},
                                                      {0x4000, 0x4000, 8, 0, 0, kPc1600PageBHalves},
                                                      {0x8000, 0x4000, 8, 256},
                                                      {0xC000, 0x4000, 2, 0}};
        addTarget("SC7852", std::make_unique<debug::Z80CpuView>(m.sc7852()),
                  {space("memory", false, pages), space("io", false, {}, 256), space("io-written", true, {}, 256)},
                  {{"bank", {debug::attach::kBanks.begin(), debug::attach::kBanks.end()}}});
        // PV gates the CE-150 ROM window on the LH5803's bus.
        addTarget("LH5803",
                  std::make_unique<debug::LhCpuView>(m.lh5803(), debug::CpuKind::LH5803, "LH5803",
                                                     [&m](bool pu, bool pv) { m.lh5803Memory().updatePUPV(pu, pv); }),
                  lhSpaces(), lhQualifier());
    }
    ~PC1600Debugging() override { detachAll(); }

    CellRead peekCell(std::size_t target, std::size_t space, std::uint64_t address, BankSelect bank) const override {
        PC1600Machine& m = m_machine;
        if (target == kZ80) {
            if (space == 1) {   // io: read only where reading has no effect (the bank registers)
                switch (address) {
                case 0x28: return CellRead{CellRead::Value, m.bank().slot2VerticalBank()};
                case 0x31: return CellRead{CellRead::Value, m.bank().readPort31()};
                case 0x3C: return CellRead{CellRead::Value, m.bank().readPort3C()};
                default: return CellRead{CellRead::Unreadable, 0};
                }
            }
            if (space == 2) {
                const int w = m.sc7852().ioWritten(static_cast<std::uint8_t>(address));
                return w < 0 ? CellRead{CellRead::NoneWritten, 0} : CellRead{CellRead::Value, std::uint64_t(w)};
            }
            PageBanked b(m, static_cast<std::uint16_t>(address), bank);
            return CellRead{CellRead::Value, m.memory().peek(static_cast<std::uint16_t>(address))};
        }
        const auto a = static_cast<std::uint16_t>(address);
        if (space == 2) {
            const int w = m.lh5803().me1Written(a);
            return w < 0 ? CellRead{CellRead::NoneWritten, 0} : CellRead{CellRead::Value, std::uint64_t(w)};
        }
        LhBanked b(m, bank);
        bool readable = false;
        const std::uint8_t v = m.lh5803Memory().debugPeek(a, space == 1, &readable);
        return readable ? CellRead{CellRead::Value, v} : CellRead{CellRead::Unreadable, 0};
    }
    bool pokeCell(std::size_t target, std::size_t space, std::uint64_t address, std::uint8_t value, BankSelect bank) override {
        if (space == 2) return false;   // the written views are what the CPUs wrote
        // I/O and ME1: a real OUT or store, with its effects, as the CPU's.
        if (space == 1) {
            if (target == kZ80) {
                m_machine.sc7852().debugOut(static_cast<std::uint8_t>(address), value);
            } else {
                LhBanked b(m_machine, bank);
                m_machine.lh5803().debugStoreME1(static_cast<std::uint16_t>(address), value);
            }
            return true;
        }
        if (target == kZ80) {
            PageBanked b(m_machine, static_cast<std::uint16_t>(address), bank);
            return m_machine.pokeMemory(static_cast<std::uint16_t>(address), &value, 1);
        }
        // The LH5803's ME0 0000-7FFF is the Z-80's 8000-FFFF; the rest is ROM or I/O.
        std::uint16_t z80 = 0;
        if (!LH5803SharedMemory::toZ80Address(static_cast<std::uint16_t>(address), &z80)) return false;
        return m_machine.pokeMemory(z80, &value, 1);
    }
    // Memory where the Z-80's memory takes a write (internal RAM, a memory
    // card in a slot), under the bank; the Z-80's ports and the LH5803's
    // ME1 are I/O; the LH5803's ME0 0000-7FFF is the Z-80's 8000-FFFF.
    calcu::machine::CellKind cellKindOf(std::size_t target, std::size_t space, std::uint64_t address,
                                        BankSelect bank) const override {
        using calcu::machine::CellKind;
        if (space == 1) return CellKind::Device;
        if (space != 0) return CellKind::Fixed;
        if (target == kZ80) {
            PageBanked b(m_machine, static_cast<std::uint16_t>(address), bank);
            return m_machine.memory().isWritable(static_cast<std::uint16_t>(address)) ? CellKind::Memory : CellKind::Fixed;
        }
        std::uint16_t z80 = 0;
        if (!LH5803SharedMemory::toZ80Address(static_cast<std::uint16_t>(address), &z80)) return CellKind::Fixed;
        return m_machine.memory().isWritable(z80) ? CellKind::Memory : CellKind::Fixed;
    }
    int bankAt(std::size_t target, std::uint16_t address) const override {
        if (target != kZ80) return -1;
        return static_cast<int>(*codeBank(kZ80, address, z80Banks()).bank);
    }
    std::vector<debug::BankField> bankState(std::size_t target) const override {
        if (target != kZ80)
            return {{"PU", m_machine.lh5803().pu() ? "1" : "0"}, {"PV", m_machine.lh5803().pv() ? "1" : "0"}};
        static const char* const kPages[4] = {"Page A (0000-3FFF)", "Page B (4000-7FFF)", "Page C (8000-BFFF)",
                                              "Page D (C000-FFFF)"};
        std::vector<debug::BankField> list;
        for (int p = 0; p < 4; p++) list.push_back({kPages[p], "bank " + bankName(kZ80, std::uint16_t(p << 14))});
        return list;
    }
    CodeBank codeBank(std::size_t target, std::uint16_t address, const Z80BankPorts& ports) const override {
        if (target != kZ80) return {};
        switch (address >> 14) {
        case 0: return {ports.port31 & 0x01u, std::nullopt};
        case 1: {
            const std::uint32_t bank = (ports.port31 >> 1) & 0x07u;
            // Bank 3's halves: the named banks 3a (vertical bank 0, 3DH bit 2 = 1) and 3b (1).
            if (bank == 3) return {bank, (ports.port3d & 0x04) ? 0u : 1u};
            return {bank, std::nullopt};
        }
        case 2: {
            const std::uint32_t bank = (ports.port31 >> 4) & 0x07u;
            // Slot 2's banks: its module's vertical bank (port 28H).
            if (bank == 2 || bank == 3) return {bank, std::uint32_t{ports.port28}};
            return {bank, std::nullopt};
        }
        default: return {(ports.port31 >> 7) & 0x01u, std::nullopt};
        }
    }
    Z80BankPorts z80Banks() const override { return m_machine.memory().traceBanks(); }
    std::string bankName(std::size_t target, std::uint16_t address) const override {
        if (target != kZ80) return {};
        const CodeBank b = codeBank(kZ80, address, z80Banks());
        const calcu::machine::SpaceInfo& memory = this->target(kZ80).info().spaces[0];
        if (const calcu::machine::NamedBank* n = calcu::debugger::namedBankAt(&memory, address, *b.bank, b.vbank))
            return n->name;
        return std::to_string(*b.bank);
    }
    std::string bankRefused(std::size_t target, const std::string& bank, std::uint16_t address) const override {
        if (target != kZ80) return {};
        const bool pageB = address >> 14 == 1;
        if (pageB && bank == "3")
            return "Page B (4000-7FFF) has no plain bank 3: its two ROM halves are bank 3a (P1-B3, port 3DH bit 2 = 1) "
                   "and bank 3b (P1-B3B, bit 2 = 0); give bank 3a or 3b.";
        if (!pageB && (bank == "3a" || bank == "3b"))
            return "Bank " + bank + " is page B's (4000-7FFF) only; elsewhere give the page's bank as a number.";
        return {};
    }

protected:
    std::size_t busOwner() const override { return m_machine.sc7852Owns() ? kZ80 : kLh5803; }
    Ticks runCore(Ticks n) override { return m_machine.runCycles(n); }
    void stepCore() override { m_machine.step(); }
    std::uint64_t elapsed() const override { return m_machine.elapsedTStates(); }
    ::DebugStop consumeCoreStop() override { return m_machine.consumeDebugStop(); }
    void attachWatchSet(std::size_t target, calcu::debugger::WatchSet* w) override { m_machine.setWatches(target == kZ80 ? 1 : 2, w); }

private:
    // A page bank (and vertical bank) of a bank= / vbank= for one access,
    // put back after it: port 31H's field of the address's page; on page B
    // port 3DH's latch (the vertical bank of 3a or 3b), on page C port 28H. Page C's vertical bank is the
    // module's own latch, set by OUT (28H) on the bus: it is driven for the
    // access and driven back to what it was (the OUT of the CPU is not, so
    // io-written keeps the CPU's value).
    struct PageBanked {
        PC1600Machine& m;
        std::uint8_t port31, port28, port3d;
        bool vbank = false, romHalf = false;
        PageBanked(PC1600Machine& machine, std::uint16_t address, BankSelect b)
            : m(machine), port31(machine.bank().readPort31()), port28(machine.bank().slot2VerticalBank()),
              port3d(machine.bank().port3DLatch()) {
            if (b.bank) {
                static const int kShift[4] = {0, 1, 4, 7};
                static const int kMask[4] = {0x01, 0x07, 0x07, 0x01};
                const int page = address >> 14;
                const auto field = static_cast<std::uint8_t>((*b.bank & kMask[page]) << kShift[page]);
                m.bank().writePort31(static_cast<std::uint8_t>((port31 & ~(kMask[page] << kShift[page])) | field));
            }
            if (b.vbank && address >> 14 == 1) {
                romHalf = true;
                m.bank().writePort3D(static_cast<std::uint8_t>(*b.vbank ? port3d & ~0x04 : port3d | 0x04));
            } else if (b.vbank) {
                vbank = true;
                m.memory().writeIO(0x28, static_cast<std::uint8_t>(*b.vbank));
            }
        }
        ~PageBanked() {
            m.bank().writePort31(port31);
            if (romHalf) m.bank().writePort3D(port3d);
            if (vbank) m.memory().writeIO(0x28, port28);
        }
    };
    struct LhBanked {
        PC1600Machine& m;
        bool set = false;
        LhBanked(PC1600Machine& machine, BankSelect b) : m(machine) {
            if (!b.bank) return;
            set = true;
            m.lh5803Memory().updatePUPV((*b.bank & 2) != 0, (*b.bank & 1) != 0);
        }
        ~LhBanked() {
            if (set) m.lh5803Memory().updatePUPV(m.lh5803().pu(), m.lh5803().pv());
        }
    };
    PC1600Machine& m_machine;
};

} // namespace

std::unique_ptr<SharpDebugging> makeSharpDebugging(PC1500Machine& m) { return std::make_unique<PC1500Debugging>(m); }
std::unique_ptr<SharpDebugging> makeSharpDebugging(PC1600Machine& m) { return std::make_unique<PC1600Debugging>(m); }

} // namespace sharp
