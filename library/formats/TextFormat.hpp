#pragma once
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

// ── The small pieces of text the INSPECTOR's views are made of ──────────
//
// Every product's views print sizes, address ranges, bit names and runs of
// memory the same way; the tables are TextTable's, the dumps HexDump's.
namespace calcu::formats {

/// printf into a std::string (at most 511 bytes).
std::string fmt(const char* format, ...)
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(printf, 1, 2)))
#endif
    ;

/// A size as the views print it: "16K" for whole kilobytes, "197 B" else.
std::string sizeLabel(std::uint32_t bytes);

/// "8000–9FFF"; `digits` 5 or 6 for an offset into a large module.
inline std::string range(std::uint32_t lo, std::uint32_t hi, int digits = 4) {
    return fmt("%0*X–%0*X", digits, unsigned(lo), digits, unsigned(hi));
}

/// The names of the set bits of `v`, separated by `sep`; "—" for none.
inline std::string bits(std::uint8_t v, std::initializer_list<std::pair<int, const char*>> names,
                        const char* sep = " ") {
    std::string s;
    for (const auto& [bit, name] : names)
        if (v & (1u << bit)) s += (s.empty() ? "" : sep) + std::string(name);
    return s.empty() ? "—" : s;
}

inline std::string decodeOnOff(std::uint8_t v) { return v ? "on" : "off"; }

/// `parts` joined with " · ".
inline std::string joinDots(const std::vector<std::string>& parts) {
    std::string s;
    for (const std::string& p : parts) s += (s.empty() ? "" : " · ") + p;
    return s;
}

/// A view's lines under its "── title ──" line.
inline std::vector<std::string> titled(const std::string& title, std::vector<std::string> body) {
    body.insert(body.begin(), "── " + title + " ──");
    return body;
}

/// A run of `step`-byte blocks that scan()'s `answer` gives the same `who`.
template <class T>
struct Run {
    std::uint32_t lo, hi;
    T who;
};

/// `[lo, hi]` in `step`-byte blocks, merged into runs of the same
/// `answer(addr)`: where each part of an address space goes.
template <class F>
auto scan(std::uint32_t lo, std::uint32_t hi, std::uint32_t step, F answer) {
    using T = decltype(answer(std::uint16_t()));
    std::vector<Run<T>> runs;
    for (std::uint32_t a = lo; a <= hi; a += step) {
        T who = answer(std::uint16_t(a));
        if (!runs.empty() && runs.back().who == who && runs.back().hi + 1 == a)
            runs.back().hi = a + step - 1;
        else
            runs.push_back({a, a + step - 1, std::move(who)});
    }
    return runs;
}

} // namespace calcu::formats
