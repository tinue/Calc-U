#include "debugger/MiniAsm.hpp"

#include <algorithm>
#include <cctype>

#include "debugger/TextFields.hpp"
#include "formats/Number.hpp"
#include "machine/Names.hpp"

namespace calcu::debugger {

namespace {

constexpr const char* kUsage = "usage: asm ADDR [insn[; insn…]] [bank=…] [cpu=…] | asm undo [all]";

bool space(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }
bool identStart(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }
bool ident(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

std::string trimmed(std::string_view s) {
    std::size_t a = 0, b = s.size();
    while (a < b && space(s[a])) ++a;
    while (b > a && space(s[b - 1])) --b;
    return std::string(s.substr(a, b - a));
}

std::string hex4(std::uint32_t v) { return hexDigits(v, 4); }

// The pieces of a one-line `asm` between its `;`s, outside quotes (a `'`
// right after a name, as in `af'`, opens none).
std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> out;
    std::string cur;
    char quote = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quote) {
            if (c == quote) quote = 0;
        } else if (c == '"' || (c == '\'' && !(i > 0 && ident(text[i - 1])))) {
            quote = c;
        } else if (c == ';') {
            out.push_back(trimmed(cur));
            cur.clear();
            continue;
        }
        cur += c;
    }
    out.push_back(trimmed(cur));
    out.erase(std::remove(out.begin(), out.end(), std::string()), out.end());
    return out;
}

// The global labels a line starts with (`loop:`, `a: b:`).
std::vector<std::string> labelsOf(const std::string& line) {
    std::vector<std::string> out;
    std::size_t i = 0;
    for (;;) {
        while (i < line.size() && space(line[i])) ++i;
        if (i >= line.size() || !identStart(line[i])) break;
        std::size_t j = i;
        while (j < line.size() && ident(line[j])) ++j;
        std::size_t k = j;
        while (k < line.size() && space(line[k])) ++k;
        if (k >= line.size() || line[k] != ':') break;
        out.push_back(line.substr(i, j - i));
        i = k + 1;
    }
    return out;
}

// Whether a line holds `.org`, which would move the bytes off ADDR.
bool movesOrigin(const std::string& line) {
    std::string l = calcu::machine::lowerAscii(line);
    const std::size_t comment = l.find(';');
    if (comment != std::string::npos) l.resize(comment);
    for (std::size_t at = l.find(".org"); at != std::string::npos; at = l.find(".org", at + 1)) {
        const bool before = at == 0 || space(l[at - 1]) || l[at - 1] == ':';
        const bool after = at + 4 >= l.size() || !ident(l[at + 4]);
        if (before && after) return true;
    }
    return false;
}

// `$pc` as the target's next address.
std::string withPc(const std::string& expr, std::uint64_t pc) {
    std::string out;
    for (std::size_t i = 0; i < expr.size(); ++i) {
        if (expr[i] == '$' && i + 2 < expr.size() + 0 && std::tolower(static_cast<unsigned char>(expr[i + 1])) == 'p' &&
            std::tolower(static_cast<unsigned char>(expr[i + 2])) == 'c' && (i + 3 >= expr.size() || !ident(expr[i + 3]))) {
            out += "0x" + hex4(static_cast<std::uint32_t>(pc & 0xFFFF));
            i += 2;
            continue;
        }
        out += expr[i];
    }
    return out;
}

// What a refusal of the write names: ADDR and its qualifier.
std::string where(std::uint16_t address, const Qualifier& key) {
    return hex4(address) + (key.any() ? " (" + key.describe() + ")" : std::string());
}

// Writes `bytes` at `address` only where every cell is memory, known
// without writing (DebugTarget::cellKind: never a store to probe, so no
// I/O is touched); `before` the cells as they were. A store the target
// still refuses (a memory module that drops it) puts the cells written so
// far back. "" when written, else why nothing was.
std::string writeCells(calcu::machine::DebugTarget& t, std::size_t space, calcu::machine::BankSelect bank,
                       std::uint16_t address, const Qualifier& key, const std::vector<std::uint8_t>& bytes,
                       std::vector<std::uint8_t>* before) {
    using calcu::machine::CellKind;
    before->clear();
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        const auto at = static_cast<std::uint16_t>(address + i);
        switch (t.cellKind(space, at, bank)) {
        case CellKind::Memory: break;
        case CellKind::Device: return where(at, key) + " is I/O (a device's register); asm writes no I/O. Nothing written.";
        case CellKind::Fixed: return where(at, key) + " can't be written (ROM, or no memory there); nothing written.";
        case CellKind::Unknown:
            return "Whether " + where(at, key) + " can be written is not known without writing it; nothing written.";
        }
        const calcu::machine::CellRead c = t.peek(space, at, bank);
        if (c.kind != calcu::machine::CellRead::Value) return where(at, key) + " can't be read; nothing written.";
        before->push_back(static_cast<std::uint8_t>(c.value));
    }
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (t.poke(space, static_cast<std::uint16_t>(address + i), bytes[i], bank)) continue;
        for (std::size_t k = 0; k < i; ++k) t.poke(space, static_cast<std::uint16_t>(address + k), (*before)[k], bank);
        return where(static_cast<std::uint16_t>(address + i), key) + " did not take the byte (ROM?); nothing written.";
    }
    return {};
}

} // namespace

bool MiniAssembler::isCommand(std::string_view line) {
    std::size_t i = 0;
    while (i < line.size() && space(line[i])) ++i;
    if (line.substr(i, 3) != "asm") return false;
    return i + 3 == line.size() || space(line[i + 3]);
}

void MiniAssembler::forget() {
    records_.clear();
    block_.reset();
}

void MiniAssembler::forgetOverlapping(std::size_t target, std::size_t space, std::uint16_t lo, std::uint16_t hi) {
    records_.erase(std::remove_if(records_.begin(), records_.end(),
                                  [&](const Record& r) {
                                      const MiniAsmWrite& w = r.write;
                                      if (w.target != target || w.space != space || w.count == 0) return false;
                                      const unsigned last = unsigned(w.address) + unsigned(w.count) - 1;
                                      return w.address <= hi && last >= lo;
                                  }),
                   records_.end());
}

MiniAsmReply MiniAssembler::run(const std::string& line, const MiniAsmContext& ctx) {
    if (block_) return blockLine(line, ctx);
    MiniAsmReply r;
    if (!isCommand(line)) {
        r.error = kUsage;
        return r;
    }
    const std::string args = trimmed(trimmed(line).substr(3));
    return command(args, ctx);
}

MiniAsmReply MiniAssembler::command(const std::string& args, const MiniAsmContext& ctx) {
    MiniAsmReply r;
    const auto refuse = [&r](std::string why) {
        r.error = std::move(why);
        return r;
    };
    if (!setup_ || !setup_->assemble || !ctx.debugging || ctx.debugging->targetCount() == 0)
        return refuse("This machine has no assembler for the console.");
    // The words: `undo [all]`, else ADDR and qualifiers in any order, then the source.
    std::vector<std::pair<std::string, std::size_t>> words;   // word, where it starts
    for (std::size_t i = 0; i < args.size();) {
        while (i < args.size() && space(args[i])) ++i;
        if (i >= args.size()) break;
        std::size_t j = i;
        while (j < args.size() && !space(args[j])) ++j;
        words.emplace_back(args.substr(i, j - i), i);
        i = j;
    }
    if (words.empty()) return refuse(kUsage);
    if (words[0].first == "undo") {
        if (words.size() == 1) return undo(false, ctx);
        if (words.size() == 2 && words[1].first == "all") return undo(true, ctx);
        return refuse(kUsage);
    }
    std::string addrText, cpu;
    std::vector<std::pair<std::string, std::string>> fields;
    std::size_t sourceAt = args.size();
    for (const auto& [w, at] : words) {
        const std::size_t eq = w.find('=');
        const std::string name = eq == std::string::npos ? std::string() : w.substr(0, eq);
        const attach::Key* key = setup_->keys && !name.empty() ? attach::find(setup_->keys->listing, name) : nullptr;
        if (name == "cpu") {
            cpu = w.substr(eq + 1);
            continue;
        }
        if (key && key->qualifier) {
            fields.emplace_back(name, w.substr(eq + 1));
            continue;
        }
        if (addrText.empty()) {
            addrText = w;
            continue;
        }
        sourceAt = at;
        break;
    }
    if (addrText.empty()) return refuse(kUsage);

    // The target and its `.cpu`.
    calcu::machine::Debugging& d = *ctx.debugging;
    std::size_t target = std::min(ctx.target, d.targetCount() - 1);
    const auto cpuOf = [this](const calcu::machine::DebugTargetId& id) {
        for (const auto& [c, t] : setup_->cpus)
            if (t == id) return c;
        return std::string();
    };
    std::string asCpu = cpuOf(d.target(target).info().name);
    if (!cpu.empty()) {
        std::string base = calcu::machine::lowerAscii(cpu);
        for (const auto& [v, b] : setup_->variants)
            if (v == base) base = b;
        std::optional<std::size_t> named;
        for (std::size_t i = 0; i < d.targetCount(); ++i)
            if (cpuOf(d.target(i).info().name) == base) named = i;
        if (!named) return refuse("cpu=" + cpu + ": this machine has no such CPU.");
        if (*named != target && !ctx.anyTarget)
            return refuse("cpu=" + cpu + " is not the CPU of this thread (" + (asCpu.empty() ? "none" : asCpu) + ").");
        target = *named;
        asCpu = calcu::machine::lowerAscii(cpu);
    }
    calcu::machine::DebugTarget& t = d.target(target);
    if (asCpu.empty()) return refuse("The console has no assembler for " + t.info().name.value + ".");
    if (!ctx.stopped) return refuse("The machine is running; pause it to assemble into memory.");

    // ADDR.
    const ExpressionContext ex = ctx.expressions ? ctx.expressions(target) : expressionContext(t);
    const ExpressionResult a = evaluate(withPc(addrText, t.nextAddress()), ex);
    if (!a.ok) return refuse("ADDR " + addrText + ": " + a.error);
    if (a.value < 0 || a.value > 0xFFFF) return refuse("ADDR " + addrText + " is not an address from 0 to FFFF.");
    Place place;
    place.target = target;
    place.cpu = asCpu;
    place.address = static_cast<std::uint16_t>(a.value);

    // The qualifier, onto the write.
    for (const auto& [name, value] : fields) {
        const attach::Key& key = *attach::find(setup_->keys->listing, name);
        std::string why;
        if (!attach::checkScalar(key, value, &why)) return refuse(name + "=" + value + ": " + attach::describe(key) + ".");
        if (key.kind == attach::Kind::Choice) place.key.fields.push_back(attach::qualifierField(key, value));
        else place.key.fields.push_back(attach::qualifierField(key, static_cast<std::uint32_t>(*formats::parseNumber(value))));
    }
    if (!place.key.fits(t.info())) return refuse(place.key.describe() + " is no qualifier of " + t.info().name.value + ".");
    if (const std::string why = place.key.refusedAt(t, place.address); !why.empty()) return refuse(why);
    const std::optional<calcu::machine::WriteSelect> select = t.writeSelect(place.key.wanted(t.info()), place.address);
    if (!select) return refuse("Can't write at " + where(place.address, place.key) + ".");
    place.select = *select;

    const std::string source = sourceAt < args.size() ? args.substr(sourceAt) : std::string();
    const std::vector<std::string> lines = splitLines(source);
    if (lines.empty()) {
        block_ = place;
        r.lines.push_back("Assembling at " + where(place.address, place.key) +
                          ": a line each, written as entered; an empty line or . ends.");
        return r;
    }
    return put(place, lines, false, ctx);
}

MiniAsmReply MiniAssembler::blockLine(const std::string& line, const MiniAsmContext& ctx) {
    const std::string l = trimmed(line);
    if (l.empty() || l == ".") {
        MiniAsmReply r;
        r.lines.push_back("End of the block at " + hex4(block_->address) + ".");
        block_.reset();
        return r;
    }
    if (!ctx.stopped) {
        MiniAsmReply r;
        r.error = "The machine is running; pause it to assemble into memory (the block goes on at " + hex4(block_->address) + ").";
        return r;
    }
    MiniAsmReply r = put(*block_, {line}, true, ctx);
    if (r.written) block_->address = static_cast<std::uint16_t>(block_->address + r.written->count);
    else if (!r.error.empty()) r.error += " The block goes on at " + hex4(block_->address) + ".";
    return r;
}

MiniAsmReply MiniAssembler::put(const Place& place, const std::vector<std::string>& lines, bool labels,
                                const MiniAsmContext& ctx) {
    MiniAsmReply r;
    for (const std::string& l : lines)
        if (movesOrigin(l)) {
            r.error = "asm writes at ADDR: leave out .org.";
            return r;
        }
    calcu::machine::DebugTarget& t = ctx.debugging->target(place.target);

    // The source: `.cpu`, the symbols, `.org`, the lines.
    std::set<std::string> own;   // the labels the lines define: theirs, not the session's
    for (const std::string& l : lines)
        for (const std::string& n : labelsOf(l)) own.insert(n);
    std::vector<std::pair<std::string, std::uint16_t>> symbols;
    std::set<std::string> seen;
    std::set<std::string>& refused = refused_[place.cpu];
    if (ctx.symbols)
        ctx.symbols(place.target, place.address, place.key, [&](const std::string& name, std::uint16_t value) {
            if (name.empty() || own.count(name) || refused.count(name) || !seen.insert(name).second) return;
            symbols.emplace_back(name, value);
        });
    const std::string path = "/repl/asm-" + std::to_string(nextSource_++) + ".asm";
    const std::string bin = path.substr(0, path.size() - 4) + ".bin";
    std::optional<AsmAnswer> answer;
    for (int round = 0; round < 4; ++round) {
        std::string text = ".cpu " + place.cpu + "\n";
        for (const auto& [name, value] : symbols) text += name + " = 0x" + hex4(value) + "\n";
        text += ".org 0x" + hex4(place.address) + "\n";
        for (const std::string& l : lines) text += l + "\n";
        const std::vector<std::uint8_t> bytes(text.begin(), text.end());
        answer = setup_->assemble(path, [&](const std::string& p) -> std::optional<std::vector<std::uint8_t>> {
            if (p == path) return bytes;
            return std::nullopt;
        });
        if (!answer) {
            r.error = "This machine has no assembler for the console.";
            return r;
        }
        if (answer->ok) break;
        // Names cuasm refuses as symbols (lines 2 … symbols + 1) go.
        std::set<std::size_t> bad;
        for (const AsmDiagnostic& dg : answer->diagnostics)
            if (dg.severity == "error" && dg.file == path && dg.line >= 2 && std::size_t(dg.line) < symbols.size() + 2)
                bad.insert(std::size_t(dg.line) - 2);
        if (bad.empty()) break;
        std::vector<std::pair<std::string, std::uint16_t>> kept;
        for (std::size_t i = 0; i < symbols.size(); ++i) {
            if (bad.count(i)) refused.insert(symbols[i].first);
            else kept.push_back(symbols[i]);
        }
        symbols = std::move(kept);
    }
    if (!answer->ok) {
        r.diagnostics = answer->rendered;
        r.error = "Not assembled; nothing written.";
        return r;
    }
    r.warnings = answer->rendered;
    std::vector<std::uint8_t> bytes;
    if (answer->files.size() == 1 && answer->files.front().path == bin) bytes = answer->files.front().bytes;
    else if (!answer->files.empty()) {
        r.error = "The lines make " + std::to_string(answer->files.size()) +
                  " files; asm writes one block of bytes at ADDR. Nothing written.";
        return r;
    }
    if (std::size_t(place.address) + bytes.size() > 0x10000) {
        r.error = "The bytes run past FFFF; nothing written.";
        return r;
    }

    const std::size_t sp = place.select.space;
    const calcu::machine::BankSelect bank = place.select.bank;
    Record rec;
    if (std::string why = writeCells(t, sp, bank, place.address, place.key, bytes, &rec.before); !why.empty()) {
        r.error = std::move(why);
        return r;
    }

    MiniAsmWrite& w = rec.write;
    w.record = nextRecord_++;
    w.target = place.target;
    w.space = sp;
    w.codeSpace = sp == t.info().codeSpace;
    w.bank = bank;
    w.key = place.key;
    w.address = place.address;
    w.count = bytes.size();
    if (labels)
        for (const std::string& l : lines)
            for (const std::string& n : labelsOf(l)) w.labels.emplace_back(n, place.address);

    // What it wrote, as the disassembly shows it.
    for (const auto& [n, v] : w.labels) r.lines.push_back(hex4(v) + "  " + n + ":");
    for (std::size_t o = 0; o < bytes.size();) {
        const auto at = static_cast<std::uint16_t>(place.address + o);
        std::vector<std::uint64_t> cells(bytes.begin() + static_cast<std::ptrdiff_t>(o), bytes.end());
        calcu::machine::DecodeInput in;
        in.code = &cells;
        if (ctx.name) in.name = [&ctx, &place](std::uint64_t x) { return ctx.name(place.target, static_cast<std::uint16_t>(x)); };
        std::optional<calcu::machine::Decoded> dec = w.codeSpace ? t.decodeWith(at, in) : std::nullopt;
        std::size_t len = dec && dec->cells ? dec->cells : 1;
        std::string text = dec ? dec->text : std::string();
        if (!dec || len > bytes.size() - o) {
            if (len > bytes.size() - o) len = bytes.size() - o;
            text = ".db ";
            for (std::size_t k = 0; k < len; ++k) text += (k ? ", 0x" : "0x") + hexDigits(bytes[o + k], 2);
        }
        std::string hexBytes;
        for (std::size_t k = 0; k < len; ++k) hexBytes += (k ? " " : "") + hexDigits(bytes[o + k], 2);
        if (hexBytes.size() < 14) hexBytes.resize(14, ' ');
        r.lines.push_back(hex4(at) + "  " + hexBytes + "  " + text);
        o += len;
    }
    r.written = w;
    records_.push_back(std::move(rec));
    return r;
}

MiniAsmReply MiniAssembler::undo(bool all, const MiniAsmContext& ctx) {
    MiniAsmReply r;
    if (records_.empty()) {
        r.error = "Nothing to undo.";
        return r;
    }
    if (!ctx.stopped) {
        r.error = "The machine is running; pause it to undo.";
        return r;
    }
    while (!records_.empty()) {
        const Record& rec = records_.back();
        const MiniAsmWrite& w = rec.write;
        if (w.target >= ctx.debugging->targetCount()) {
            r.error = "The machine has changed; nothing more to undo.";
            records_.clear();
            break;
        }
        calcu::machine::DebugTarget& t = ctx.debugging->target(w.target);
        std::vector<std::uint8_t> now;
        if (std::string why = writeCells(t, w.space, w.bank, w.address, w.key, rec.before, &now); !why.empty()) {
            r.error = why + " Not undone.";
            break;
        }
        std::string line = "Undone: " + hex4(w.address);
        if (w.count > 1) line += "-" + hex4(static_cast<std::uint32_t>(w.address + w.count - 1));
        line += " (" + std::to_string(w.count) + (w.count == 1 ? " byte" : " bytes");
        for (const auto& [n, v] : w.labels) line += ", " + n;
        line += ")";
        r.lines.push_back(line);
        r.undone.push_back(w);
        records_.pop_back();
        if (!all) break;
    }
    return r;
}

} // namespace calcu::debugger
