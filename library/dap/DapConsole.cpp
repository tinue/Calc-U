// The Debug Console's commands (`evaluate` with context `repl`): the
// mini-assembler (debugger/MiniAsm) on the frame's thread, with the
// session's symbols; docs/DAP.md, Debug Console commands.

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "dap/DapSession.hpp"
#include "debugger/RunControl.hpp"
#include "debugger/TextFields.hpp"
#include "machine/Names.hpp"

namespace calcu::dap {

namespace {

using calcu::debugger::Qualifier;
using calcu::debugger::SourceMap;

// Whether a binding of key `key` counts for code at `addr` under the write's
// qualifier `written`: a binding without one always; with one given, every
// field of the binding's is one of the write's; else the binding's holds
// there now.
bool keyFits(const Qualifier& key, const Qualifier& written, int thread, std::uint16_t addr,
             const calcu::debugger::BankMatch& match) {
    if (!key.any()) return true;
    if (!written.any()) return match(thread, key, addr);
    for (const Qualifier::Field& f : key.fields) {
        const bool found = std::any_of(written.fields.begin(), written.fields.end(), [&f](const Qualifier::Field& w) {
            return w.name == f.name && calcu::machine::sameIgnoringCase(w.value, f.value);
        });
        if (!found) return false;
    }
    return true;
}

} // namespace

bool DapSession::consoleCommand(const Value& args) const {
    if (textOf(args, "context") != "repl") return false;
    return asm_.inBlock() || calcu::debugger::MiniAssembler::isCommand(textOf(args, "expression"));
}

void DapSession::forgetAsm() {
    asm_.forget();
    asmMarks_.clear();
}

void DapSession::console(const Value& args, Body* body, std::string* error) {
    const DapTargets t = targets();
    const int frameId = static_cast<int>(intOf(args, "frameId", t.busOwner() * 1000));
    const int thread = std::max(1, frameId / 1000);
    const calcu::debugger::BankMatch match = t.bankMatch();

    calcu::debugger::MiniAsmContext mc;
    mc.debugging = t.debugging();
    mc.target = t.targetIndex(thread);
    mc.stopped = runControl().paused();
    mc.expressions = [this, frameId](std::size_t) { return frameContext(frameId); };
    // The symbols in lookup order (loaded bindings newest first, then
    // static ones), of the thread, where their qualifier holds.
    mc.symbols = [this, thread, match](std::size_t, std::uint16_t addr, const Qualifier& written,
                                       const calcu::debugger::MiniAsmContext::Each& each) {
        const std::vector<SourceMap::Binding>& all = map_.bindings();
        const auto give = [&](const SourceMap::Binding& b) {
            if (b.stale || b.thread != thread || !keyFits(b.key, written, thread, addr, match)) return;
            for (const auto& [name, value] : b.listing.symbols) each(name, value);
        };
        for (std::size_t i = all.size(); i-- > 0;)
            if (all[i].loaded) give(all[i]);
        for (const SourceMap::Binding& b : all)
            if (!b.loaded) give(b);
    };
    mc.name = [this, thread, match](std::size_t, std::uint16_t addr) { return map_.symbolAt(thread, addr, match); };

    const calcu::debugger::MiniAsmReply r = asm_.run(textOf(args, "expression"), mc);

    bool rebind = false;
    for (const calcu::debugger::MiniAsmWrite& w : r.undone) {
        const auto it = asmMarks_.find(w.record);
        if (it != asmMarks_.end()) {
            map_.unmarkWritten(it->second.lines);
            if (it->second.labels) map_.remove(it->second.labels);
            asmMarks_.erase(it);
        }
        if (w.count)
            event("memory", Body{{"memoryReference", Value(memoryReference(thread, w.address, !w.codeSpace))},
                                 {"offset", Value(0)},
                                 {"count", Value(static_cast<std::int64_t>(w.count))}});
        rebind = true;
    }
    if (r.written) {
        const calcu::debugger::MiniAsmWrite& w = *r.written;
        AsmMarks marks;
        if (w.codeSpace && w.count) {
            // A write over a bound listing line's bytes makes that line stale.
            const auto hi = static_cast<std::uint16_t>(w.address + w.count - 1);
            marks.lines = map_.markWritten(thread, w.address, hi, [&](const SourceMap::Binding& b) {
                return keyFits(b.key, w.key, thread, w.address, match);
            });
        }
        if (!w.labels.empty()) {
            calcu::debugger::Listing labels;
            labels.format = "asm";
            for (const auto& [name, value] : w.labels) labels.symbols[name] = value;
            marks.labels = map_.addStatic(thread, std::move(labels), w.key, "the console's asm labels");
        }
        asmMarks_[w.record] = std::move(marks);
        if (w.count)
            event("memory", Body{{"memoryReference", Value(memoryReference(thread, w.address, !w.codeSpace))},
                                 {"offset", Value(0)},
                                 {"count", Value(static_cast<std::int64_t>(w.count))}});
        rebind = true;
    }
    if (rebind) sendBreakpointChanges(rebindListings());

    if (!r.warnings.empty()) output(r.warnings);
    if (!r.diagnostics.empty()) output(r.diagnostics, "important");
    std::string text;
    for (const std::string& l : r.lines) text += (text.empty() ? "" : "\n") + l;
    if (!r.error.empty()) {
        if (!text.empty()) output(text);
        *error = r.error;
        return;
    }
    body->push_back({"result", Value(text)});
    body->push_back({"variablesReference", Value(0)});
}

} // namespace calcu::dap
