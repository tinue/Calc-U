#include "dap/DapTargets.hpp"

#include <cstdio>
#include <utility>

namespace calcu::dap {

namespace {

calcu::machine::DecodeInput inputOf(const std::function<std::string(std::uint16_t)>& symbols,
                                    const std::vector<std::uint64_t>* code = nullptr) {
    calcu::machine::DecodeInput in;
    in.code = code;
    if (symbols) in.name = [&symbols](std::uint64_t a) { return symbols(static_cast<std::uint16_t>(a)); };
    return in;
}

// A cell the target cannot decode, as data.
Decoded dataCell(bool readable, std::uint64_t cell) {
    if (!readable) return {"??", 1};
    char buf[24];
    std::snprintf(buf, sizeof buf, ".db 0x%02llX", static_cast<unsigned long long>(cell));
    return {buf, 1};
}

} // namespace

DapTargets::DapTargets(calcu::machine::Debugging* debugging) : m_debugging(debugging) {}

std::size_t DapTargets::indexOf(int thread) const {
    const std::size_t n = m_debugging ? m_debugging->targetCount() : 0;
    return thread == 1 || n == 0 ? 0 : n - 1;
}

calcu::machine::DebugTarget& DapTargets::target(int thread) const { return m_debugging->target(indexOf(thread)); }

calcu::machine::DebugTargetId DapTargets::targetId(int thread) const { return target(thread).info().name; }

int DapTargets::threadNamed(const calcu::machine::DebugTargetId& id) const {
    if (!valid()) return 0;
    for (std::size_t i = 0; i < m_debugging->targetCount(); ++i)
        if (m_debugging->target(i).info().name == id) return threadOf(i);
    return 0;
}

std::vector<Thread> DapTargets::threads() const {
    std::vector<Thread> list;
    if (!valid()) return list;
    for (std::size_t i = 0; i < m_debugging->targetCount(); ++i) {
        const calcu::machine::TargetInfo& info = m_debugging->target(i).info();
        list.push_back({threadOf(i), info.label.empty() ? info.name.value : info.label});
    }
    return list;
}

std::string DapTargets::threadName(int thread) const {
    for (const Thread& th : threads())
        if (th.id == thread) return th.name;
    return {};
}

int DapTargets::busOwner() const { return valid() ? threadOf(m_debugging->current()) : 1; }

std::vector<Register> DapTargets::registers(int thread) const {
    const calcu::machine::DebugTarget& t = target(thread);
    std::vector<Register> list;
    const auto& infos = t.info().registers;
    for (std::size_t i = 0; i < infos.size(); ++i) list.push_back({infos[i].name, t.readRegister(i), infos[i].bits, infos[i].flags});
    return list;
}

std::vector<calcu::machine::HistoryEntry> DapTargets::history(int thread, std::size_t count) const {
    return target(thread).history(count);
}

std::vector<Register> DapTargets::registersOf(int thread, const calcu::machine::HistoryEntry& entry) const {
    const auto& infos = target(thread).info().registers;
    std::vector<Register> list;
    for (std::size_t i = 0; i < entry.registers.size() && i < infos.size(); ++i)
        list.push_back({infos[i].name, entry.registers[i], infos[i].bits, infos[i].flags});
    return list;
}

bool DapTargets::readRegister(int thread, const std::string& name, std::uint64_t* value) const {
    return target(thread).readRegisterNamed(name, value);
}
bool DapTargets::writeRegister(int thread, const std::string& name, std::uint64_t value) const {
    return target(thread).writeRegisterNamed(name, value);
}
std::uint16_t DapTargets::pc(int thread) const { return static_cast<std::uint16_t>(target(thread).nextAddress()); }

bool DapTargets::setPc(int thread, std::uint16_t addr) const {
    calcu::machine::DebugTarget& t = target(thread);
    for (const char* name : {"PC", "P"})
        if (t.writeRegisterNamed(name, addr)) return pc(thread) == addr;
    return false;
}

bool DapTargets::peek(int thread, bool second, std::uint16_t addr, std::uint8_t* value) const {
    const calcu::machine::DebugTarget& t = target(thread);
    const calcu::machine::CellRead c = t.peek(t.info().codeSpace + (second ? 1 : 0), addr, {});
    if (c.kind != calcu::machine::CellRead::Value) return false;
    *value = static_cast<std::uint8_t>(c.value);
    return true;
}
bool DapTargets::poke(int thread, bool second, std::uint16_t addr, std::uint8_t value) const {
    calcu::machine::DebugTarget& t = target(thread);
    return t.poke(t.info().codeSpace + (second ? 1 : 0), addr, value, {});
}

std::vector<calcu::machine::NamedValue> DapTargets::memoryState(int thread) const { return target(thread).memoryState(); }

bool DapTargets::qualifierHolds(int thread, const calcu::debugger::Qualifier& key, std::uint16_t addr) const {
    return key.holds(target(thread), addr);
}

Decoded DapTargets::decode(int thread, std::uint16_t addr, const std::function<std::string(std::uint16_t)>& symbols) const {
    const calcu::machine::DebugTarget& t = target(thread);
    if (const auto d = t.decodeWith(addr, inputOf(symbols))) return {d->text, d->cells ? d->cells : 1};
    const calcu::machine::CellRead c = t.peek(t.info().codeSpace, addr, {});
    return dataCell(c.kind == calcu::machine::CellRead::Value, c.value);
}

Decoded DapTargets::decode(int thread, const calcu::machine::HistoryEntry& entry,
                           const std::function<std::string(std::uint16_t)>& symbols) const {
    const calcu::machine::DebugTarget& t = target(thread);
    if (const auto d = t.decodeWith(entry.address, inputOf(symbols, &entry.code))) return {d->text, d->cells ? d->cells : 1};
    if (entry.text) return {*entry.text, 1};
    return dataCell(!entry.code.empty(), entry.code.empty() ? 0 : entry.code.front());
}

calcu::debugger::ExpressionContext DapTargets::expressionContext(int thread,
                                                                 std::function<bool(const std::string&, std::int64_t*)> symbols) const {
    return calcu::debugger::expressionContext(target(thread), std::move(symbols));
}

calcu::debugger::BankMatch DapTargets::bankMatch() const {
    return [self = *this](int t, const calcu::debugger::Qualifier& k, std::uint16_t a) {
        return self.valid() && self.qualifierHolds(t, k, a);
    };
}
calcu::debugger::CodePeek DapTargets::codePeek() const {
    return [self = *this](int t, std::uint16_t a, std::uint8_t* v) { return self.valid() && self.peek(t, false, a, v); };
}

} // namespace calcu::dap
