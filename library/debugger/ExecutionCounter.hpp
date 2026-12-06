#pragma once
#include "machine/DebugTarget.hpp"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

// The execution counter: per cell of a target's space, and by the bank
// (and vertical bank) switched in where the cell is banked, how often an instruction there was
// carried out and how often an instruction read and wrote the cell (its
// marks). The profile, the coverage and a product's own views (Calc-U-59's
// ROM heatmap) read it; it counts while one of them is on. One per run
// control; it runs on the session's thread. A machine that feeds its
// instructions itself feeds them here (machine::ExecutionSink); the
// targets that offer accessMarks report their accesses here
// (machine::AccessObserver).

namespace calcu::debugger {

class ExecutionCounter final : public machine::ExecutionSink, public machine::AccessObserver {
public:
    struct Cell {
        std::size_t target = 0, space = 0;
        std::optional<std::uint32_t> bank;   // none: not banked, or the target does not say
        std::optional<std::uint32_t> vbank;  // with a bank: the vertical bank, where the target gives one
        std::uint64_t address = 0;
        std::uint64_t exec = 0, read = 0, write = 0;
    };
    // Who wants the counts; counting runs while any is on. The first of
    // the profile and the coverage turned on starts the counts afresh, the
    // second joins them.
    enum User : unsigned { Profile = 1, Coverage = 2, Product = 4 };

    void setUser(User u, bool on);
    // Called when counting starts or stops (the run control hands the
    // counter to the machine as its sink, or takes it back).
    void onStartOrStop(std::function<void()> f) { startedOrStopped_ = std::move(f); }
    bool user(User u) const { return (users_ & u) != 0; }
    bool counting() const { return users_ != 0; }
    // Read and write marks, from the targets that report accesses; only while counting.
    void setMarks(bool on) { marks_ = on; }
    bool marks() const { return marks_ && counting(); }

    // The machine's targets and spaces: a space of at most kFlatCells cells
    // (a bank window's cells, for a bank and for a vertical bank) is
    // counted in flat arrays, any other in a map. A layout other than the
    // one counted clears the counts.
    void layout(const machine::Debugging*);
    static constexpr std::uint64_t kFlatCells = std::uint64_t{1} << 20;

    void executed(std::size_t target, std::size_t space, std::optional<std::uint32_t> bank, std::uint64_t address,
                  std::optional<std::uint32_t> vbank = std::nullopt) {
        bump(&Plane::exec, &Counts::exec, target, space, bank, vbank, address);
    }
    // machine::ExecutionSink: an instruction in the target's code space.
    void ran(std::size_t target, std::uint64_t address, std::optional<std::uint32_t> bank,
             std::optional<std::uint32_t> vbank) override {
        executed(target, codeSpace(target), bank, address, vbank);
    }
    // The exec array of the code space outside any bank; it stays where it
    // is until another layout (the run control then sets the sink again).
    Direct direct(std::size_t target) override;
    // machine::AccessObserver: a read or write mark.
    void accessed(std::size_t target, std::size_t space, std::uint64_t address, std::optional<std::uint32_t> bank,
                  bool write) override {
        if (write) bump(&Plane::write, &Counts::write, target, space, bank, std::nullopt, address);
        else bump(&Plane::read, &Counts::read, target, space, bank, std::nullopt, address);
    }
    // The code space of a target, as the layout gave it (0 without one).
    std::size_t codeSpace(std::size_t target) const {
        return target < shape_.size() ? shape_[target].codeSpace : 0;
    }
    // Whether a target of the layout reports its accesses for marks.
    bool anyMarks() const;

    void clear();
    // Grows with each clear: a view that keeps counts of its own sees it.
    std::uint64_t clears() const { return clears_; }

    // The exec counts of [first, first + count) of one space and bank.
    std::vector<std::uint64_t> execs(std::size_t target, std::size_t space, std::optional<std::uint32_t> bank,
                                     std::uint64_t first, std::uint64_t count,
                                     std::optional<std::uint32_t> vbank = std::nullopt) const;
    // Every cell counted, by target, space, bank (none first), vertical
    // bank (none first) and address.
    std::vector<Cell> cells() const;

private:
    struct Counts {
        std::uint64_t exec = 0, read = 0, write = 0;
    };
    // The cells [first, first + count) of a space in one bank (or none),
    // each array allocated at its first count; count 0: all go to the map.
    struct Plane {
        std::uint64_t first = 0, count = 0;
        std::vector<std::uint64_t> exec, read, write;
    };
    // A bank window's planes: one per bank, and one per bank and vertical
    // bank (made at the first count with a vertical bank).
    struct WindowPlanes {
        std::uint64_t first = 0, count = 0;
        std::uint32_t firstBank = 0, banks = 0;
        std::uint32_t vbanks = 0;   // the vertical banks counted flat; 0: all in the map
        std::vector<Plane> byBank, byVbank;   // [bank - firstBank], [(bank - firstBank) * vbanks + vbank]
    };
    struct SpacePlanes {
        Plane plain;
        std::vector<WindowPlanes> windows;   // in the order of SpaceInfo::banked
    };
    struct SpaceShape {
        std::uint64_t size = 0;
        std::vector<machine::BankWindow> banked;
        bool operator==(const SpaceShape&) const = default;
    };
    struct TargetShape {
        std::string name;
        std::size_t codeSpace = 0;
        bool accessMarks = false;
        std::vector<SpaceShape> spaces;
        bool operator==(const TargetShape&) const = default;
    };
    using Key = std::tuple<std::size_t, std::size_t, std::optional<std::uint32_t>, std::optional<std::uint32_t>,
                           std::uint64_t>;

    // The plane of a cell, or null (the map). Without `make` a vertical
    // bank's plane not made yet is null too.
    Plane* plane(std::size_t target, std::size_t space, std::optional<std::uint32_t> bank,
                 std::optional<std::uint32_t> vbank, std::uint64_t address, bool make);
    const Plane* plane(std::size_t target, std::size_t space, std::optional<std::uint32_t> bank,
                       std::optional<std::uint32_t> vbank, std::uint64_t address) const {
        return const_cast<ExecutionCounter*>(this)->plane(target, space, bank, vbank, address, false);
    }
    void bump(std::vector<std::uint64_t> Plane::*cells, std::uint64_t Counts::*field, std::size_t target,
              std::size_t space, std::optional<std::uint32_t> bank, std::optional<std::uint32_t> vbank,
              std::uint64_t address) {
        Plane* p = plane(target, space, bank, vbank, address, true);
        if (p && address - p->first < p->count) {
            std::vector<std::uint64_t>& v = p->*cells;
            if (v.empty()) v.resize(static_cast<std::size_t>(p->count));
            ++v[static_cast<std::size_t>(address - p->first)];
        } else {
            ++(overflow_[Key{target, space, bank, vbank, address}].*field);
        }
    }

    unsigned users_ = 0;
    bool marks_ = false;
    std::function<void()> startedOrStopped_;
    std::vector<TargetShape> shape_;
    std::vector<std::vector<SpacePlanes>> planes_;   // by target and space, as shape_
    std::map<Key, Counts> overflow_;
    std::uint64_t clears_ = 0;
};

// A product's window on the exec counts of one range of one space (no bank)
// since its own start: while on it is the counter's Product user, and a
// clear of the counter or a reset of its own does not disturb the other.
// Calc-U-59's ROM heatmap.
class ExecutionWindow {
public:
    ExecutionWindow(std::size_t target, std::size_t space, std::uint64_t first, std::uint64_t count)
        : target_(target), space_(space), first_(first), acc_(count, 0), base_(count, 0) {}
    void setOn(ExecutionCounter&, bool on);
    bool on() const { return on_; }
    void reset(const ExecutionCounter&);   // the counts from zero
    // The counts since the start or the last reset, each modulo 2^32.
    std::vector<std::uint32_t> counts(const ExecutionCounter&);

private:
    void fold(const ExecutionCounter&);
    std::size_t target_, space_;
    std::uint64_t first_;
    std::vector<std::uint64_t> acc_, base_;   // counted until the last fold; the counter's counts then
    std::uint64_t clears_ = 0;
    bool on_ = false;
};

} // namespace calcu::debugger
