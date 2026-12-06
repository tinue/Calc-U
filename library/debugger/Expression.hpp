#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace calcu::machine {
class DebugTarget;
}

// ── Debugger expressions ─────────────────────────────────────────────────
//
// A small C-like integer expression language for breakpoint conditions and
// hit counts, logpoint `{expr}` interpolation, watch/hover/REPL evaluation
// and register edits:
//
//   literals   0x7A00  $7A00  &7A00 (hex)   42 (decimal)
//   names      registers and flags of the debug target (case-insensitive),
//              then symbols from the loaded listings
//   memory     [addr] byte, w[addr] word in the target's byte order,
//              #[addr] byte of its second address space (the LH580x's ME1)
//   operators  ! ~ - (unary)  * / %  + -  << >>  < <= > >=  == !=  &  ^  |
//              &&  ||  and parentheses, with C precedence
//
// Values are 64-bit signed; comparisons and logic yield 0 or 1.

namespace calcu::debugger {

struct ExpressionContext {
    /// A register, flag or symbol by (lower-case) name.
    std::function<bool(const std::string& name, int64_t* value)> lookup;
    /// A byte without side effects; false if unreadable. `second` only for #[].
    std::function<bool(uint16_t addr, bool second, uint8_t* value)> readByte;
    bool bigEndian = false; ///< a word's high byte first
};

struct ExpressionResult {
    bool ok = false;
    int64_t value = 0;
    std::string error; ///< set when !ok, e.g. "unknown name 'foo'"
};

/// An expression parsed once, to be run many times (breakpoint conditions,
/// logpoint parts). Running it gives exactly what evaluate() gives for the
/// same text and context -- the same value, or the same first error:
/// syntax errors are kept in the program at the point where they occurred,
/// so an error from evaluating something before them still wins.
class CompiledExpression {
public:
    static CompiledExpression compile(const std::string& text);
    ExpressionResult run(const ExpressionContext& ctx) const;

private:
    enum class Code : uint8_t { Const, Name, Mem, Unary, Binary, Fail };
    struct Op {
        Code code = Code::Const;
        char sub = 0;       ///< Unary: ! ~ - ; Binary: the operator (see compile()); Mem: 'b', 'w' or '#'
        int64_t value = 0;  ///< Const; Name / Fail: index into m_strings
    };
    friend class ExpressionCompiler;
    std::vector<Op> m_ops;
    std::vector<std::string> m_strings; ///< Name: the name as written, then lower-cased; Fail: the message
};

/// compile(text).run(ctx).
ExpressionResult evaluate(const std::string& text, const ExpressionContext& ctx);

/// The context of `target` now: its registers and flags by name
/// (readRegisterNamed), then `symbols`; its code space and the space after
/// it (#[]) without side effects; its byte order.
ExpressionContext expressionContext(const calcu::machine::DebugTarget& target,
                                    std::function<bool(const std::string&, int64_t*)> symbols = {});

} // namespace calcu::debugger
