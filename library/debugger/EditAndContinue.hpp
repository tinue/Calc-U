#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "debugger/CuasmListing.hpp"
#include "debugger/Listing.hpp"

// ── Edit and continue ────────────────────────────────────────────────────
//
// What the DAP's `<p>/apply` decides before an edited program goes into a
// machine in place (docs/DAP.md, Edit and continue): where the PC goes
// when it stands on a line of the old program, and which label moved
// first. Both from the old and the new program's records and the client's
// line edits since the old one was assembled; nothing here touches a
// machine.

namespace calcu::debugger {

/// `deleted` old lines from `line` (1-based, in the old text) replaced by
/// `inserted` new ones; `deleted` 0: lines inserted before `line`.
struct LineEdit {
    int line = 1;
    int deleted = 0;
    int inserted = 0;
};

/// A source's edits, in order and apart, by its absolute path.
using LineEdits = std::map<std::string, std::vector<LineEdit>>;

/// Where old line `line` of a file with `edits` is now. None: an edit
/// took it, `*changed` telling whether it was replaced (else deleted).
std::optional<int> newLineOf(const std::vector<LineEdit>& edits, int line, bool* changed);

struct PcMove {
    bool onProgram = false;   ///< the PC is on a line of the old program; else it stays
    std::uint16_t to = 0;     ///< where it goes (with onProgram and no refusal)
    std::string refusal;      ///< why it cannot go anywhere; empty: it can
    std::string file;         ///< the old line's file (absolute)
    int oldLine = 0, newLine = 0;
};

/// The PC's way from the old program to the new one: the old line it is
/// on (and the offset into that line's bytes), through `edits` to the new
/// line, to the same offset there. Refused when the line was deleted or
/// replaced, has no code now, or its bytes differ.
PcMove movePc(const Listing& old, const Listing& now, const LineEdits& edits, std::uint16_t pc);

struct MovedLabel {
    std::string name, file;   ///< file: absolute
    int line = 0;
    std::optional<int> by;    ///< none: the label is gone
};

/// The first label of `old`, by address, that the new program has
/// elsewhere or not at all; none: no label moved.
std::optional<MovedLabel> firstMovedLabel(const CuasmProgram& old, const CuasmProgram& now);

/// "Labels moved by +2 from COUNT (main.asm:24) on: …" / "Label COUNT
/// (main.asm:24) is gone: …".
std::string movedLabelText(const MovedLabel& moved);

} // namespace calcu::debugger
