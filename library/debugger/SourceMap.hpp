#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "debugger/Listing.hpp"
#include "debugger/Qualifier.hpp"

// ── Source map ───────────────────────────────────────────────────────────
//
// Which source line an address belongs to, and the reverse, across all
// listings the debugger knows. A listing is bound to one CPU (thread) and
// optionally a bank qualifier, in one of two ways:
//
//  - loaded: it came with a program the debugger just loaded, and owns
//    exactly the loaded range. A newer load replaces the loaded bindings
//    its range overlaps -- the emulator knows which listing matches which
//    bytes because it put them there.
//  - static: attached as-is (typically ROM listings), in attach order.
//  - checked by line: a static binding that never goes stale as a whole
//    (a published ROM source, a document disassembled on the fly). Each
//    line counts only while its own bytes are in memory, so a source of a
//    bank that is not switched in, or of a ROM half that is not seen,
//    shows nowhere.
//
// Lookups prefer loaded bindings (newest first), then static ones. A
// binding whose bytes don't match memory is stale and takes no part.

namespace calcu::debugger {

/// Whether `key` matches the machine's state for `addr` on `thread` now
/// (DebugTarget::qualifierMatches(), for a qualifier that fits the target).
using BankMatch = std::function<bool(int thread, const Qualifier& key, uint16_t addr)>;
/// A side-effect-free code byte read; false if unreadable.
using CodePeek = std::function<bool(int thread, uint16_t addr, uint8_t* value)>;

struct SourceLocation {
    std::string file; ///< absolute path
    int line = 0;     ///< 1-based
    int binding = 0;
};

class SourceMap {
public:
    /// Lookup tables of one binding, built when it is added.
    struct Index {
        std::map<uint16_t, size_t> byAddr;                  // line start -> index into listing.lines
        std::map<int, std::map<int, uint16_t>> byFileLine;  // file index -> line -> first address
        std::map<uint16_t, std::string> labels;             // value -> name, values in [lo, hi] only
    };
    struct Binding {
        int id = 0;
        int thread = 1;
        Qualifier key;
        bool loaded = false;
        uint16_t lo = 0, hi = 0xFFFF; ///< inclusive; the loaded range (static: everything)
        std::string name;             ///< the listing path, for messages
        Listing listing;
        bool stale = false;
        bool checkLines = false;      ///< never stale as a whole: each line is checked by lookup()
        int checked = 0, mismatched = 0; ///< last verification
        Index index;
        /// Lines (indices into listing.lines) a write went over (markWritten):
        /// they take no part, the rest of the binding does.
        std::set<size_t> staleLines;
    };

    /// With `checkLines`, a static binding checked by line (above).
    int addStatic(int thread, Listing listing, const Qualifier& key, const std::string& name, bool checkLines = false);
    /// Replaces the loaded bindings of `thread` whose range overlaps [lo, hi].
    int addLoaded(int thread, Listing listing, const Qualifier& key, uint16_t lo, uint16_t hi, const std::string& name);
    void clear() { m_bindings.clear(); m_nextId = 1; }
    void remove(int id);

    const Binding* binding(int id) const;

    /// A line of a binding.
    struct LineRef {
        int binding = 0;
        size_t line = 0;   ///< index into listing.lines
        bool operator==(const LineRef&) const = default;
    };
    /// A write went over [lo, hi] of `thread`: the lines of the bindings
    /// `which` takes whose bytes it overlaps go stale, the rest of each
    /// binding stays. Returns the lines it marked.
    std::vector<LineRef> markWritten(int thread, uint16_t lo, uint16_t hi, const std::function<bool(const Binding&)>& which);
    /// The lines take part again (an undone write).
    void unmarkWritten(const std::vector<LineRef>& lines);
    const std::vector<Binding>& bindings() const { return m_bindings; }

    /// Compares each listing line's bytes (within the binding's range, and
    /// only where its bank qualifier holds right now) with memory. Any
    /// difference marks the binding stale (one checked by line stays).
    /// Returns the mismatching lines.
    int verify(int id, const BankMatch& match, const CodePeek& peek);

    /// The source line of the instruction at `addr`. With `peek`, the
    /// line's bytes must also still be in memory (else false: show the
    /// disassembly instead).
    bool lookup(int thread, uint16_t addr, const BankMatch& match, SourceLocation* out,
                const CodePeek& peek = {}) const;

    struct CodeAddress {
        int thread = 1;
        uint16_t addr = 0;
        Qualifier key;
        int binding = 0;
    };
    /// Addresses of `file`:`line`, or of the next line below it that has
    /// code; *resolvedLine receives that line (0 if none).
    std::vector<CodeAddress> addressesFor(const std::string& file, int line, int* resolvedLine) const;

    /// Whether any live binding has code from `file`.
    bool knowsFile(const std::string& file) const;

    /// A symbol and the binding that defines it: loaded bindings newest
    /// first, then static ones; stale bindings don't count.
    struct SymbolInfo {
        uint16_t value = 0;
        int thread = 1;
        Qualifier key;
        int binding = 0;
    };
    bool findSymbol(const std::string& name, SymbolInfo* info) const;
    /// findSymbol()'s value.
    bool symbolValue(const std::string& name, uint16_t* value) const;
    /// A label whose value is exactly `addr` in a binding of `thread`, or "".
    /// With `match`, only a binding whose bank qualifier holds at `addr`
    /// now: in a bank window the same address has a name per bank.
    std::string symbolAt(int thread, uint16_t addr, const BankMatch& match = {}) const;
    /// The highest label of a live binding of `thread` at or below `addr`
    /// and at most `within` below it, whose bank qualifier holds there now;
    /// false: none.
    bool labelAtOrBefore(int thread, uint16_t addr, uint16_t within, const BankMatch& match, uint16_t* at,
                         std::string* name) const;

private:
    int add(Binding b);
    /// Calls `f` on each binding in lookup order -- loaded ones newest
    /// first, then static ones -- until it returns true.
    template <typename F>
    bool firstOf(F f) const {
        for (size_t i = m_bindings.size(); i-- > 0;)
            if (m_bindings[i].loaded && f(m_bindings[i])) return true;
        for (const Binding& b : m_bindings)
            if (!b.loaded && f(b)) return true;
        return false;
    }

    std::vector<Binding> m_bindings;
    int m_nextId = 1;
};

} // namespace calcu::debugger
