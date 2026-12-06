#include "debugger/ExecutionCounter.hpp"
#include <algorithm>

namespace calcu::debugger {

namespace {

// A window with more banks, or more planes of a bank and a vertical bank,
// is counted in the map.
constexpr std::uint32_t kFlatBanks = 256;
constexpr std::uint32_t kFlatVbankPlanes = 4096;

// The vertical banks of a window: its vbanks, or those its named banks
// select (page B's bank 3 of a PC-1600: 3a and 3b).
std::uint32_t vbanksOf(const machine::BankWindow& w) {
    std::uint32_t n = w.vbanks;
    for (const auto& b : w.named) n = std::max(n, b.vbank + 1);
    return n;
}

} // namespace

void ExecutionCounter::setUser(User u, bool on) {
    const unsigned was = users_;
    constexpr unsigned kViews = Profile | Coverage;
    if (on && (u & kViews) && !(was & kViews)) clear();
    users_ = on ? (users_ | u) : (users_ & ~static_cast<unsigned>(u));
    if ((was != 0) != (users_ != 0) && startedOrStopped_) startedOrStopped_();
}

void ExecutionCounter::layout(const machine::Debugging* d) {
    std::vector<TargetShape> shape;
    for (std::size_t t = 0; d && t < d->targetCount(); ++t) {
        const machine::TargetInfo& info = d->target(t).info();
        TargetShape ts{info.name.value, info.codeSpace, info.offers.accessMarks, {}};
        for (const auto& s : info.spaces) ts.spaces.push_back(SpaceShape{s.size, s.banked});
        shape.push_back(std::move(ts));
    }
    if (shape == shape_) return;
    // Counts of other targets or spaces would name cells the machine does not have.
    shape_ = std::move(shape);
    planes_.clear();
    for (const TargetShape& t : shape_) {
        std::vector<SpacePlanes>& spaces = planes_.emplace_back();
        for (const SpaceShape& s : t.spaces) {
            SpacePlanes& p = spaces.emplace_back();
            if (s.size <= kFlatCells) p.plain.count = s.size;
            for (const auto& w : s.banked) {
                WindowPlanes& wp = p.windows.emplace_back();
                wp.first = w.first;
                wp.count = w.count;
                wp.firstBank = w.firstBank;
                if (w.count > kFlatCells || w.banks > kFlatBanks) continue;   // the map
                wp.banks = w.banks;
                wp.byBank.assign(w.banks, Plane{w.first, w.count, {}, {}, {}});
                const std::uint32_t v = vbanksOf(w);
                if (v != 0 && std::uint64_t{v} * w.banks <= kFlatVbankPlanes) wp.vbanks = v;
            }
        }
    }
    clear();
}

bool ExecutionCounter::anyMarks() const {
    return std::any_of(shape_.begin(), shape_.end(), [](const TargetShape& t) { return t.accessMarks; });
}

// In place: a machine may hold a plane's exec array (direct()).
void ExecutionCounter::clear() {
    for (auto& spaces : planes_)
        for (auto& s : spaces) {
            auto zero = [](Plane& p) {
                for (auto* v : {&p.exec, &p.read, &p.write}) std::fill(v->begin(), v->end(), 0);
            };
            zero(s.plain);
            for (auto& w : s.windows) {
                for (auto& p : w.byBank) zero(p);
                for (auto& p : w.byVbank) zero(p);
            }
        }
    overflow_.clear();
    ++clears_;
}

ExecutionCounter::Plane* ExecutionCounter::plane(std::size_t target, std::size_t space,
                                                 std::optional<std::uint32_t> bank,
                                                 std::optional<std::uint32_t> vbank, std::uint64_t address,
                                                 bool make) {
    if (target >= planes_.size() || space >= planes_[target].size()) return nullptr;
    SpacePlanes& s = planes_[target][space];
    if (!bank) return vbank ? nullptr : &s.plain;
    for (WindowPlanes& w : s.windows) {
        if (address - w.first >= w.count) continue;
        if (*bank < w.firstBank || *bank - w.firstBank >= w.banks) return nullptr;
        const std::uint32_t b = *bank - w.firstBank;
        if (!vbank) return &w.byBank[b];
        if (*vbank >= w.vbanks) return nullptr;
        if (w.byVbank.empty()) {
            if (!make) return nullptr;
            w.byVbank.assign(static_cast<std::size_t>(w.banks) * w.vbanks, Plane{w.first, w.count, {}, {}, {}});
        }
        return &w.byVbank[static_cast<std::size_t>(b) * w.vbanks + *vbank];
    }
    return nullptr;
}

machine::ExecutionSink::Direct ExecutionCounter::direct(std::size_t target) {
    Plane* p = plane(target, codeSpace(target), std::nullopt, std::nullopt, 0, true);
    if (!p || p->count == 0) return {};
    if (p->exec.empty()) p->exec.resize(static_cast<std::size_t>(p->count));
    return Direct{p->exec.data(), p->first, p->count};
}

std::vector<std::uint64_t> ExecutionCounter::execs(std::size_t target, std::size_t space,
                                                   std::optional<std::uint32_t> bank, std::uint64_t first,
                                                   std::uint64_t count, std::optional<std::uint32_t> vbank) const {
    std::vector<std::uint64_t> out(static_cast<std::size_t>(count), 0);
    for (std::uint64_t i = 0; i < count; ++i) {
        const std::uint64_t a = first + i;
        const Plane* p = plane(target, space, bank, vbank, a);
        if (p && a - p->first < p->count) {
            if (!p->exec.empty()) out[i] = p->exec[static_cast<std::size_t>(a - p->first)];
        } else if (const auto it = overflow_.find(Key{target, space, bank, vbank, a}); it != overflow_.end()) {
            out[i] = it->second.exec;
        }
    }
    return out;
}

std::vector<ExecutionCounter::Cell> ExecutionCounter::cells() const {
    std::vector<Cell> out;
    auto add = [&out](std::size_t t, std::size_t s, std::optional<std::uint32_t> bank,
                      std::optional<std::uint32_t> vbank, const Plane& p) {
        if (p.exec.empty() && p.read.empty() && p.write.empty()) return;
        auto at = [](const std::vector<std::uint64_t>& v, std::size_t i) { return v.empty() ? 0 : v[i]; };
        for (std::size_t i = 0; i < p.count; ++i) {
            const Cell c{t, s, bank, vbank, p.first + i, at(p.exec, i), at(p.read, i), at(p.write, i)};
            if (c.exec || c.read || c.write) out.push_back(c);
        }
    };
    for (std::size_t t = 0; t < planes_.size(); ++t)
        for (std::size_t s = 0; s < planes_[t].size(); ++s) {
            const SpacePlanes& sp = planes_[t][s];
            add(t, s, std::nullopt, std::nullopt, sp.plain);
            for (const WindowPlanes& w : sp.windows) {
                for (std::uint32_t b = 0; b < w.byBank.size(); ++b) add(t, s, w.firstBank + b, std::nullopt, w.byBank[b]);
                for (std::size_t i = 0; i < w.byVbank.size(); ++i)
                    add(t, s, w.firstBank + static_cast<std::uint32_t>(i / w.vbanks),
                        static_cast<std::uint32_t>(i % w.vbanks), w.byVbank[i]);
            }
        }
    for (const auto& [k, c] : overflow_)
        out.push_back(Cell{std::get<0>(k), std::get<1>(k), std::get<2>(k), std::get<3>(k), std::get<4>(k), c.exec,
                           c.read, c.write});
    std::sort(out.begin(), out.end(), [](const Cell& a, const Cell& b) {
        return std::tie(a.target, a.space, a.bank, a.vbank, a.address) <
               std::tie(b.target, b.space, b.bank, b.vbank, b.address);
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
