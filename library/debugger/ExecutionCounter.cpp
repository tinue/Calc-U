#include "debugger/ExecutionCounter.hpp"
#include <algorithm>

namespace calcu::debugger {

bool ExecutionCounter::SpaceShape::operator==(const SpaceShape& o) const {
    if (size != o.size || banked.size() != o.banked.size()) return false;
    for (std::size_t i = 0; i < banked.size(); ++i) {
        const machine::BankWindow &a = banked[i], &b = o.banked[i];
        if (a.first != b.first || a.count != b.count || a.banks != b.banks || a.vbanks != b.vbanks ||
            a.firstBank != b.firstBank)
            return false;
    }
    return true;
}

void ExecutionCounter::layout(const machine::Debugging* d) {
    std::vector<TargetShape> shape;
    for (std::size_t t = 0; d && t < d->targetCount(); ++t) {
        const machine::TargetInfo& info = d->target(t).info();
        TargetShape ts{info.name.value, info.codeSpace, {}};
        for (const auto& s : info.spaces) ts.spaces.push_back(SpaceShape{s.size, s.banked});
        shape.push_back(std::move(ts));
    }
    if (shape == shape_) return;
    // Counts of other targets or spaces would name cells the machine does not have.
    shape_ = std::move(shape);
    planes_.clear();
    execCache_ = accessCache_ = Cache{};
    clear();
}

// In place: a machine may hold a plane's array (direct()).
void ExecutionCounter::clear() {
    for (auto& p : planes_) std::fill(p->cells.begin(), p->cells.end(), Counts{});
    overflow_.clear();
    ++clears_;
}

machine::ExecutionSink::Direct ExecutionCounter::direct(std::size_t target) {
    Plane& p = plane(target, codeSpace(target), std::nullopt);
    if (p.count == 0) return {};
    if (p.cells.empty()) p.cells.resize(static_cast<std::size_t>(p.count));
    static_assert(sizeof(Counts) % sizeof(std::uint64_t) == 0);
    return Direct{&p.cells.front().exec, p.first, p.count, sizeof(Counts) / sizeof(std::uint64_t)};
}

ExecutionCounter::Plane& ExecutionCounter::plane(std::size_t target, std::size_t space,
                                                 std::optional<std::uint32_t> bank) {
    for (auto& p : planes_)
        if (p->target == target && p->space == space && p->bank == bank) return *p;
    auto p = std::make_unique<Plane>();
    p->target = target;
    p->space = space;
    p->bank = bank;
    if (target < shape_.size() && space < shape_[target].spaces.size()) {
        const SpaceShape& s = shape_[target].spaces[space];
        if (!bank) {
            p->count = s.size;
        } else {
            for (const auto& w : s.banked)
                if (*bank >= w.firstBank && *bank - w.firstBank < w.banks) {
                    p->first = w.first;
                    p->count = w.count;
                    break;
                }
        }
        if (p->count > kFlatCells) p->count = 0;
    }
    planes_.push_back(std::move(p));
    return *planes_.back();
}

const ExecutionCounter::Plane* ExecutionCounter::findPlane(std::size_t target, std::size_t space,
                                                           std::optional<std::uint32_t> bank) const {
    for (const auto& p : planes_)
        if (p->target == target && p->space == space && p->bank == bank) return p.get();
    return nullptr;
}

std::vector<std::uint64_t> ExecutionCounter::execs(std::size_t target, std::size_t space,
                                                   std::optional<std::uint32_t> bank, std::uint64_t first,
                                                   std::uint64_t count) const {
    std::vector<std::uint64_t> out(static_cast<std::size_t>(count), 0);
    const Plane* p = findPlane(target, space, bank);
    for (std::uint64_t i = 0; i < count; ++i) {
        const std::uint64_t a = first + i;
        if (p && !p->cells.empty() && a >= p->first && a - p->first < p->count) {
            out[i] = p->cells[static_cast<std::size_t>(a - p->first)].exec;
        } else if (!overflow_.empty()) {
            const auto it = overflow_.find(Key{target, space, bank, a});
            if (it != overflow_.end()) out[i] = it->second.exec;
        }
    }
    return out;
}

std::vector<ExecutionCounter::Cell> ExecutionCounter::cells() const {
    std::vector<Cell> out;
    for (const auto& p : planes_)
        for (std::size_t i = 0; i < p->cells.size(); ++i) {
            const Counts& c = p->cells[i];
            if (c.touched()) out.push_back(Cell{p->target, p->space, p->bank, p->first + i, c.exec, c.read, c.write});
        }
    for (const auto& [k, c] : overflow_)
        out.push_back(Cell{std::get<0>(k), std::get<1>(k), std::get<2>(k), std::get<3>(k), c.exec, c.read, c.write});
    std::sort(out.begin(), out.end(), [](const Cell& a, const Cell& b) {
        return std::tie(a.target, a.space, a.bank, a.address) < std::tie(b.target, b.space, b.bank, b.address);
    });
    return out;
}

// ── ExecutionWindow ──────────────────────────────────────────────────────

void ExecutionWindow::fold(const ExecutionCounter& c) {
    if (!on_) return;
    if (c.clears() != clears_) {   // what ran since the last fold went with the clear
        clears_ = c.clears();
        std::fill(base_.begin(), base_.end(), 0);
    }
    const std::vector<std::uint64_t> now = c.execs(target_, space_, std::nullopt, first_, acc_.size());
    for (std::size_t i = 0; i < acc_.size(); ++i) {
        acc_[i] += now[i] - base_[i];
        base_[i] = now[i];
    }
}

void ExecutionWindow::setOn(ExecutionCounter& c, bool on) {
    fold(c);
    on_ = on;
    c.setUser(ExecutionCounter::Product, on);
    if (!on) return;
    clears_ = c.clears();
    base_ = c.execs(target_, space_, std::nullopt, first_, acc_.size());
}

void ExecutionWindow::reset(const ExecutionCounter& c) {
    fold(c);
    std::fill(acc_.begin(), acc_.end(), 0);
}

std::vector<std::uint32_t> ExecutionWindow::counts(const ExecutionCounter& c) {
    fold(c);
    std::vector<std::uint32_t> out(acc_.size());
    for (std::size_t i = 0; i < acc_.size(); ++i) out[i] = static_cast<std::uint32_t>(acc_[i]);
    return out;
}

} // namespace calcu::debugger
