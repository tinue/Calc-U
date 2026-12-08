// A program in memory (`program.debugInfo`) and edit and continue
// (`<prefix>/apply`): docs/DAP.md, Build & Load and Edit and continue.

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "dap/DapConfig.hpp"
#include "dap/DapSession.hpp"
#include "debugger/BuildAndLoad.hpp"
#include "debugger/EditAndContinue.hpp"
#include "debugger/RunControl.hpp"
#include "debugger/TextFields.hpp"
#include "files/Files.hpp"
#include "machine/Machine.hpp"

namespace calcu::dap {

using calcu::debugger::hexDigits;

bool DapSession::programInMemory(const Value& d, calcu::debugger::LoadRequest* req, InMemoryProgram* out,
                                 std::string* error) const {
    const auto bad = [error](const std::string& why) {
        *error = "Bad \"debugInfo\": " + why;
        return false;
    };
    for (const char* key : {"bin", "listing", "symbols", "address"})
        if (d.find(key)) return bad(std::string("it brings the program and its listing; leave out \"") + key + "\"");
    const std::string dir = textOf(d, "debugInfoDir");
    if (dir.empty() || !std::filesystem::path(dir).is_absolute()) return bad("\"debugInfoDir\" is not an absolute folder");
    const Value* record = d.find("debugInfo");
    std::string why;
    if (!record || !calcu::debugger::readCuasmRecord(*record, dir, &out->program, &why)) return bad(why);
    const std::size_t outputs = out->program.outputs.size();
    if (outputs != 1) return bad(std::to_string(outputs) + " outputs; a program in memory has one");
    const calcu::debugger::CuasmProgram::Output& put = out->program.outputs.front();
    if (put.bytes.empty() || put.start > 0xFFFF) return bad("its output is empty or not from 0 to &FFFF");
    // `bin` and `listing` only name it in messages: by its main source.
    req->bin = out->program.listing.files.front();
    req->listing = req->bin;
    req->image = put.bytes;
    req->given = out->program.listing;
    req->hasAddress = true;
    req->address = put.start;
    return true;
}

namespace {

// `changes`: [{path, edits: [{line, deleted, inserted}]}], edits in order
// and apart.
bool readChanges(const Value* changes, calcu::debugger::LineEdits* out, std::string* error) {
    *error = "Bad \"changes\": a list of {path, edits: [{line, deleted, inserted}]}, the edits in order and apart";
    if (!changes) return true;
    if (!changes->elements()) return false;
    for (const Value& c : *changes->elements()) {
        const std::string path = textOf(c, "path");
        const Value* edits = c.find("edits");
        if (path.empty() || !std::filesystem::path(path).is_absolute() || !edits || !edits->elements()) return false;
        std::vector<calcu::debugger::LineEdit>& list = (*out)[calcu::debugger::absolutePath(path)];
        for (const Value& e : *edits->elements()) {
            const calcu::debugger::LineEdit edit{static_cast<int>(intOf(e, "line", 0)), static_cast<int>(intOf(e, "deleted", -1)),
                                                 static_cast<int>(intOf(e, "inserted", -1))};
            if (edit.line < 1 || edit.deleted < 0 || edit.inserted < 0) return false;
            if (!list.empty()) {
                const calcu::debugger::LineEdit& last = list.back();
                if (edit.line < last.line + std::max(last.deleted, 1)) return false;
            }
            list.push_back(edit);
        }
    }
    error->clear();
    return true;
}

} // namespace

void DapSession::apply(const Value& args, Body* body, std::string* error) {
    if (!ready(error)) return;
    const auto refuse = [error](const std::string& why) { *error = "Not applied: " + why; };
    if (!inMemory_) return refuse("no program was loaded in this session with debugInfo");
    const std::string moved = textOf(args, "movedLabels", "apply");
    if (moved != "apply" && moved != "refuse") return refuse("Bad \"movedLabels\": one of apply, refuse");
    calcu::debugger::LineEdits edits;
    std::string why;
    if (!readChanges(args.find("changes"), &edits, &why)) return refuse(why);

    calcu::debugger::LoadRequest req;
    InMemoryProgram next;
    if (!programInMemory(args, &req, &next, &why)) return refuse(why);
    req.thread = inMemory_->thread;
    req.key = inMemory_->key;

    calcu::machine::Machine* m = ctx_.machine();
    const DapTargets t = targets();
    if (!m || !t.valid()) {
        *error = "No machine is running";
        return;
    }
    // The PC, where it stands on the old program.
    const std::uint16_t pc = t.pc(req.thread);
    const calcu::debugger::PcMove pcMove = calcu::debugger::movePc(inMemory_->program.listing, next.program.listing, edits, pc);
    if (!pcMove.refusal.empty()) return refuse(pcMove.refusal);
    // Labels that moved.
    const std::optional<calcu::debugger::MovedLabel> movedLabel =
        calcu::debugger::firstMovedLabel(inMemory_->program, next.program);
    const std::string movedText = movedLabel ? calcu::debugger::movedLabelText(*movedLabel) : std::string();
    if (movedLabel && moved == "refuse") return refuse(movedText);

    // The write, by the product's loader (it refuses what is not RAM).
    calcu::debugger::LoadResult r = deps_.product->loadProgram(*m, req, map_, t.bankMatch(), t.codePeek());
    if (!r.ok) return refuse(r.error);
    if (inMemory_->binding && inMemory_->binding != r.binding) map_.remove(inMemory_->binding);
    // The console's writes there are not taken back over the program.
    asm_.forgetOverlapping(t.targetIndex(req.thread), t.target(req.thread).info().codeSpace, r.lo, r.hi);
    next.thread = req.thread;
    next.key = req.key;
    next.binding = r.binding;
    inMemory_ = std::move(next);
    const bool pcMoved = pcMove.onProgram && pcMove.to != pc;
    if (pcMoved) t.setPc(req.thread, pcMove.to);

    if (movedLabel) output(movedText, "important");
    for (const std::string& w : r.warnings)
        if (w.find("don't match") != std::string::npos) output(w, "important");
    std::string message = "Applied " + calcu::files::plainFileName(req.bin) + ": " + hexDigits(r.lo, 4) + "-" + hexDigits(r.hi, 4);
    if (pcMoved) message += "; PC " + hexDigits(pc, 4) + " → " + hexDigits(pcMove.to, 4);
    output(message);
    sendBreakpointChanges(rebindListings());
    if (runControl().paused()) event("invalidated", Body{{"areas", Value(Value::Array{Value("stacks"), Value("variables")})}});

    body->push_back({"start", Value(memoryReference(req.thread, r.lo))});
    body->push_back({"end", Value(memoryReference(req.thread, r.hi))});
    if (pcMoved) body->push_back({"pc", Value(memoryReference(req.thread, pcMove.to))});
    if (movedLabel)
        body->push_back({"moved", Value(Body{{"name", Value(movedLabel->name)},
                                             {"file", Value(movedLabel->file)},
                                             {"line", Value(movedLabel->line)},
                                             {"by", movedLabel->by ? Value(*movedLabel->by) : Value("gone")}})});
}

} // namespace calcu::dap
