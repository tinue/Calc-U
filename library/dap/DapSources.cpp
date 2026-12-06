// The sources of the code a DAP session shows besides the client's
// listings: the published ROM sources the configuration's `romSources`
// names (debugger/RomSource), bound where their dump's MD5 is that of a
// ROM image the machine runs, and the documents disassembled on the fly
// where neither covers the code the CPU stands on. VS Code shows the first
// stack frame with a source; with one for frame 0 it stays on the code the
// CPU stands on, never on an older frame of the history.

#include <algorithm>
#include <cstdio>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "dap/DapSession.hpp"
#include "debugger/RomSource.hpp"
#include "files/Files.hpp"
#include "formats/Md5.hpp"
#include "machine/Catalogue.hpp"
#include "machine/Machine.hpp"
#include "sessions/MachineSession.hpp"
#include "startup/MachineControl.hpp"

namespace calcu::dap {

using calcu::debugger::Listing;
using calcu::debugger::ListingLine;
using calcu::debugger::Qualifier;
using calcu::debugger::SourceLocation;

namespace {

// The source map's names of the documents: never a path.
const std::string kDocumentKey = "dap-source:";

// The window of a document: from a known label at most this far before
// the PC (else from the PC), on this many instructions past it.
constexpr std::uint16_t kLabelWithin = 0x100;
constexpr int kAfterPc = 48;
constexpr int kMostLines = 256;

std::string hex4(std::uint32_t v) {
    char buf[8];
    std::snprintf(buf, sizeof buf, "%04X", v & 0xFFFF);
    return buf;
}

// The folders of `romSources`: one, or a list.
std::vector<std::string> foldersOf(const Value& config) {
    std::vector<std::string> out;
    const Value* v = config.find("romSources");
    if (!v) return out;
    if (const std::string* s = v->string()) {
        if (!s->empty()) out.push_back(calcu::debugger::absolutePath(*s));
    } else if (v->elements()) {
        for (const Value& item : *v->elements())
            if (const std::string* s = item.string(); s && !s->empty()) out.push_back(calcu::debugger::absolutePath(*s));
    }
    return out;
}

std::string joined(const std::vector<std::string>& list) {
    std::string s;
    for (const std::string& x : list) s += (s.empty() ? "" : ", ") + x;
    return s;
}

} // namespace

void DapSession::clearSources(bool keepDocuments) {
    map_.clear();
    romBindings_.clear();
    romBound_ = false;
    for (Generated& g : generated_) g.binding = 0;
    if (!keepDocuments) generated_.clear();
}

std::string DapSession::sourceKey(const Value& source) const {
    const std::int64_t ref = intOf(source, "sourceReference", 0);
    if (ref > 0) return kDocumentKey + std::to_string(ref);
    return calcu::debugger::absolutePath(textOf(source, "path"));
}

Value DapSession::sourceObject(const std::string& path) const {
    if (path.rfind(kDocumentKey, 0) == 0)
        for (const Generated& g : generated_)
            if (g.key == path)
                return Value::object({{"name", Value(g.name)},
                                      {"sourceReference", Value(g.ref)},
                                      {"origin", Value("disassembled by " + deps_.product->name)}});
    return Value::object({{"name", Value(calcu::files::plainFileName(path))}, {"path", Value(path)}});
}

void DapSession::source(const Value& args, Body* body, std::string* error) {
    std::int64_t ref = intOf(args, "sourceReference", 0);
    if (const Value* s = args.find("source"); s && intOf(*s, "sourceReference", 0) > 0) ref = intOf(*s, "sourceReference", 0);
    for (const Generated& g : generated_)
        if (g.ref == ref) {
            body->push_back({"content", Value(g.text)});
            body->push_back({"mimeType", Value("text/x-asm")});
            return;
        }
    *error = "No source with reference " + std::to_string(ref);
}

// ── ROM sources ───────────────────────────────────────────────────────────

void DapSession::bindRomSources() {
    for (int id : romBindings_) map_.remove(id);
    romBindings_.clear();
    for (Generated& g : generated_) {
        if (g.binding) map_.remove(g.binding);
        g.binding = 0;
    }
    bindRomSourceFiles();
    // The documents after the sources, which they then give way to.
    for (Generated& g : generated_) g.binding = map_.addChecked(g.thread, g.listing, g.qualifier, g.name);
}

void DapSession::bindRomSourceFiles() {
    romBound_ = true;
    romGeneration_ = ctx_.machineSession().generation();
    const std::vector<std::string> folders = foldersOf(attachConfig_);
    calcu::machine::Machine* m = ctx_.machine();
    const DapTargets t = targets();
    if (folders.empty() || !m || !t.valid() || !deps_.control || !deps_.control->romSet()) return;
    const calcu::roms::RomSet& roms = *deps_.control->romSet();

    // The files of the machine as built: its model's in its variant, and
    // each plugged peripheral's in its variant.
    std::set<std::string> used;
    for (const calcu::machine::RomEntry& e : m->descriptor().romsFor(m->variant())) used.insert(e.fileName);
    const calcu::machine::Catalogue& catalogue = deps_.control->product().catalogue();
    for (const calcu::machine::PlugEntry& p : m->plugged().byPlace)
        if (const calcu::machine::PeripheralDescriptor* d = catalogue.peripheral(p.peripheral))
            for (const calcu::machine::RomEntry& e : d->romsFor(p.variant)) used.insert(e.fileName);

    struct Image {
        std::string md5;
        int thread = 1;
        std::uint16_t lo = 0, hi = 0;
        Qualifier key;
    };
    std::vector<Image> images;
    for (const RomPlacement& p : deps_.product->romPlacements) {
        if (!used.count(p.file)) continue;
        const std::vector<std::uint8_t>* bytes = roms.bytes(p.file);
        if (!bytes || p.offset >= bytes->size()) continue;
        const std::size_t length = p.length ? std::min(p.length, bytes->size() - p.offset) : bytes->size() - p.offset;
        int thread = 0;
        for (const calcu::machine::DebugTargetId& cpu : p.cpus)
            if (!thread) thread = t.threadNamed(cpu);
        if (!thread || length == 0) continue;
        const std::uint32_t hi = std::min<std::uint32_t>(0xFFFF, std::uint32_t(p.address) + std::uint32_t(length) - 1);
        images.push_back({calcu::formats::md5Hex(bytes->data() + p.offset, length), thread, p.address,
                          std::uint16_t(hi), p.key});
    }

    std::vector<std::string> problems;
    const std::vector<std::string> files = calcu::debugger::findRomSources(folders, &problems);
    for (const std::string& p : problems) output("romSources: " + p, "important");
    int bound = 0;
    for (const std::string& file : files) {
        const std::string md5 = calcu::debugger::romSourceMd5Of(file);
        if (md5.empty()) continue;
        for (const Image& image : images) {
            if (image.md5 != md5) continue;
            Listing listing;
            std::string error;
            if (!calcu::debugger::readRomSource(file, &listing, &error)) {
                output("romSources: " + error, "important");
                break;
            }
            // Only the lines of the image's own range: its address space.
            std::vector<ListingLine> inside;
            for (ListingLine& l : listing.lines)
                if (l.addr >= image.lo && l.addr + l.bytes.size() - 1 <= image.hi) inside.push_back(std::move(l));
            listing.lines = std::move(inside);
            std::string where;
            for (const Thread& th : t.threads())
                if (th.id == image.thread) where = th.name;
            if (image.key.any()) where += ", " + image.key.describe();
            romBindings_.push_back(map_.addChecked(image.thread, std::move(listing), image.key, file));
            output("ROM source " + calcu::files::plainFileName(file) + " (" + where + ")");
            ++bound;
        }
    }
    if (!bound) output("romSources: no file in " + joined(folders) + " is the source of a ROM of this machine");
}

// ── Documents disassembled on the fly ─────────────────────────────────────

bool DapSession::frameSource(int thread, std::uint16_t pc, SourceLocation* out) {
    const DapTargets t = targets();
    if (map_.lookup(thread, pc, t.bankMatch(), out, t.codePeek())) return true;
    return disassembleAround(thread, pc, out);
}

bool DapSession::disassembleAround(int thread, std::uint16_t pc, SourceLocation* out) {
    const DapTargets t = targets();
    if (!t.valid()) return false;
    std::uint8_t first = 0;
    if (!t.peek(thread, false, pc, &first)) return false;   // nothing to show
    const calcu::machine::DebugTarget& target = t.target(thread);
    const std::size_t codeSpace = target.info().codeSpace;
    const calcu::debugger::SourceMap& map = map_;
    const std::function<std::string(std::uint16_t)> names = [&map, thread, match = targets().bankMatch()](std::uint16_t a) { return map.symbolAt(thread, a, match); };

    // From a label before the PC where decoding from it lands on the PC.
    std::uint16_t start = pc;
    std::uint16_t label = 0;
    std::string labelName;
    if (map_.labelAtOrBefore(thread, pc, kLabelWithin, t.bankMatch(), &label, &labelName) && label != pc) {
        std::uint32_t a = label;
        for (int i = 0; i < kMostLines && a < pc; i++) a += t.decode(thread, std::uint16_t(a)).len;
        if (a == pc) start = label;
    }

    // Where the target says which bank is in at the PC, the document holds
    // only while it is: the target's qualifier now, as the product writes it.
    const std::optional<std::uint32_t> bank = target.bankAt(codeSpace, pc);
    Qualifier key;
    if (bank) {
        const std::vector<std::string> now = target.qualifierNow();
        const auto& fields = target.info().offers.qualifier;
        for (std::size_t i = 0; i < fields.size() && i < now.size(); i++) {
            if (now[i].empty()) continue;
            const calcu::debugger::attach::Key* k = calcu::debugger::attach::find(deps_.product->keys->listing, fields[i].name);
            const std::string text = k && k->qualifier ? std::string(k->qualifier) + now[i] : fields[i].name + " " + now[i];
            key.fields.push_back({fields[i].name, now[i], text});
        }
    }

    // One line per instruction, until kAfterPc past the PC, code a source
    // covers, the end of memory, an unreadable cell, another bank, or the
    // first unconditional jump or return from the PC on.
    Listing listing;
    listing.format = "disassembly";
    std::vector<std::string> body;
    std::uint32_t a = start;
    int after = 0;
    std::uint16_t hi = start;
    while (int(listing.lines.size()) < kMostLines && after < kAfterPc && a <= 0xFFFF) {
        const std::uint16_t at = std::uint16_t(a);
        if (at != pc) {
            std::uint8_t probe = 0;
            SourceLocation other;
            if (!t.peek(thread, false, at, &probe)) break;
            if (at > pc && map_.lookup(thread, at, t.bankMatch(), &other, t.codePeek())) break;
            // Another bank, or the same number in another memory the
            // qualifier tells apart.
            if (target.bankAt(codeSpace, at) != bank || !key.holds(target, at)) break;
        }
        const Decoded d = t.decode(thread, at, names);
        if (a + d.len > 0x10000) break;
        ListingLine line;
        line.addr = at;
        std::string bytes;
        for (std::uint32_t k = 0; k < d.len; k++) {
            std::uint8_t v = 0;
            t.peek(thread, false, std::uint16_t(a + k), &v);
            line.bytes.push_back(v);
            char hex[4];
            std::snprintf(hex, sizeof hex, "%02X", v);
            bytes += hex;
        }
        if (const std::string name = map_.symbolAt(thread, at, t.bankMatch()); !name.empty()) body.push_back(name + ":");
        std::string text = "\t" + d.text;
        if (text.size() < 32) text.resize(32, ' ');
        body.push_back(text + "  ; " + hex4(at) + "  " + bytes);
        line.line = int(body.size());   // shifted by the header below
        listing.lines.push_back(std::move(line));
        hi = std::uint16_t(a + d.len - 1);
        if (a > pc) ++after;
        a += d.len;
        // What follows an unconditional jump or return need not be code
        // (a jump built in RAM is followed by data): the document ends there.
        if (at >= pc) {
            const calcu::machine::Flow f = target.flowAt(at);
            if (f == calcu::machine::Flow::Jump || f == calcu::machine::Flow::Return) break;
        }
    }
    if (listing.lines.empty()) return false;

    std::string where;
    for (const Thread& th : t.threads())
        if (th.id == thread) where = th.name;
    const std::string name = (start == label && !labelName.empty() ? labelName : hex4(start)) +
                             (key.any() ? " (" + key.describe() + ")" : "") + ".asm";
    std::vector<std::string> header = {
        "; " + hex4(start) + "-" + hex4(hi) + " on " + where + (key.any() ? ", " + key.describe() : "") +
            ", disassembled by " + deps_.product->name + ".",
        "; No listing or ROM source covers this code: each line is an instruction as it is in memory now.",
        ""};
    std::string text;
    for (const std::string& l : header) text += l + "\n";
    for (const std::string& l : body) text += l + "\n";
    for (ListingLine& l : listing.lines) l.line += int(header.size());

    Generated g;
    g.ref = generated_.empty() ? 1 : generated_.back().ref + 1;
    g.thread = thread;
    g.lo = start;
    g.hi = hi;
    g.name = name;
    g.key = kDocumentKey + std::to_string(g.ref);
    g.text = text;
    listing.files.push_back(g.key);
    g.listing = listing;
    g.qualifier = key;
    g.binding = map_.addChecked(thread, std::move(listing), key, g.name);
    generated_.push_back(std::move(g));
    // A breakpoint the client set in this document before.
    sendBreakpointChanges(breakpoints_.reresolve(map_));
    applyBreakpoints();
    return map_.lookup(thread, pc, t.bankMatch(), out, t.codePeek());
}

} // namespace calcu::dap
