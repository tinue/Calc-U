#include "debugger/EditAndContinue.hpp"

#include <algorithm>
#include <cstddef>

#include "files/Files.hpp"

namespace calcu::debugger {

std::optional<int> newLineOf(const std::vector<LineEdit>& edits, int line, bool* changed) {
    int shift = 0;
    for (const LineEdit& e : edits) {
        if (line < e.line) break;
        if (e.deleted > 0 && line < e.line + e.deleted) {
            if (changed) *changed = e.inserted > 0;
            return std::nullopt;
        }
        shift += e.inserted - e.deleted;
    }
    return line + shift;
}

namespace {

// The lines of `listing` from `file` (absolute) and `line`, in listing
// order: a macro call may give several runs of bytes.
std::vector<const ListingLine*> linesAt(const Listing& listing, const std::string& file, int line) {
    std::vector<const ListingLine*> out;
    for (const ListingLine& l : listing.lines)
        if (l.line == line && std::size_t(l.file) < listing.files.size() && listing.files[std::size_t(l.file)] == file)
            out.push_back(&l);
    return out;
}

std::string where(const std::string& file, int line) {
    return calcu::files::plainFileName(file) + ":" + std::to_string(line);
}

} // namespace

PcMove movePc(const Listing& old, const Listing& now, const LineEdits& edits, std::uint16_t pc) {
    PcMove m;
    const ListingLine* on = nullptr;
    for (const ListingLine& l : old.lines)
        if (pc >= l.addr && pc < l.addr + l.bytes.size()) {
            on = &l;
            break;
        }
    if (!on || std::size_t(on->file) >= old.files.size()) return m;
    m.onProgram = true;
    m.file = old.files[std::size_t(on->file)];
    m.oldLine = on->line;
    // Which run of the line's bytes, and where in it.
    const std::vector<const ListingLine*> before = linesAt(old, m.file, on->line);
    const std::size_t run = std::size_t(std::find(before.begin(), before.end(), on) - before.begin());
    const std::size_t offset = pc - on->addr;

    bool changed = false;
    std::optional<int> line = on->line;
    if (const auto it = edits.find(m.file); it != edits.end()) line = newLineOf(it->second, on->line, &changed);
    if (!line) {
        m.refusal = "the PC's line " + where(m.file, on->line) + (changed ? " was changed" : " was deleted");
        return m;
    }
    m.newLine = *line;
    const std::vector<const ListingLine*> after = linesAt(now, m.file, *line);
    if (run >= after.size()) {
        m.refusal = "the PC's line " + where(m.file, on->line) + " has no code now";
        return m;
    }
    if (after[run]->bytes != on->bytes || after.size() != before.size()) {
        m.refusal = "the instruction under the PC changed (" + where(m.file, *line) + ")";
        return m;
    }
    m.to = static_cast<std::uint16_t>(after[run]->addr + offset);
    return m;
}

std::optional<MovedLabel> firstMovedLabel(const CuasmProgram& old, const CuasmProgram& now) {
    std::vector<const CuasmProgram::Label*> byAddress;
    for (const CuasmProgram::Label& l : old.labels) byAddress.push_back(&l);
    std::stable_sort(byAddress.begin(), byAddress.end(),
                     [](const auto* a, const auto* b) { return a->value != b->value ? a->value < b->value : a->name < b->name; });
    for (const CuasmProgram::Label* l : byAddress) {
        const auto it = std::find_if(now.labels.begin(), now.labels.end(), [l](const auto& n) { return n.name == l->name; });
        if (it != now.labels.end() && it->value == l->value) continue;
        MovedLabel m;
        m.name = l->name;
        m.file = std::size_t(l->file) < old.listing.files.size() ? old.listing.files[std::size_t(l->file)] : std::string();
        m.line = l->line;
        if (it != now.labels.end()) m.by = int(it->value) - int(l->value);
        return m;
    }
    return std::nullopt;
}

std::string movedLabelText(const MovedLabel& moved) {
    const std::string at = moved.name + " (" + where(moved.file, moved.line) + ")";
    const char* ending = ": return addresses on the stack and addresses kept in RAM may be stale.";
    if (!moved.by) return "Label " + at + " is gone" + ending;
    const std::string by = (*moved.by > 0 ? "+" : "") + std::to_string(*moved.by);
    return "Labels moved by " + by + " from " + at + " on" + ending;
}

} // namespace calcu::debugger
