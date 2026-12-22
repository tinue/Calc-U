#include "app/SharpHarnessCommands.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Connector/PrintableBytes.hpp"
#include "Loader1403.hpp"
#include "Machine/SharpCatalogue.hpp"
#include "Machine/SharpProductKinds.hpp"
#include "Program/ProgramFile.hpp"
#include "Program/ProgramMemory.hpp"
#include "app/Families.hpp"
#include "app/SerialScripts.hpp"
#include "app/SharpAppPart.hpp"
#include "app/SharpTopics.hpp"
#include "debugger/RunState.hpp"
#include "files/Files.hpp"
#include "formats/Duration.hpp"
#include "formats/Number.hpp"
#include "harness/HarnessHost.hpp"
#include "harness/Run.hpp"
#include "machine/Machine.hpp"
#include "media/Kind.hpp"
#include "media/MediaPart.hpp"
#include "media/MediaPlace.hpp"
#include "opening/Classify.hpp"
#include "sessions/AppSession.hpp"
#include "sessions/LibraryTopics.hpp"
#include "sessions/MachineSession.hpp"
#include "sessions/Messages.hpp"

namespace cu1600 {

namespace {

using namespace calcu;
namespace fs = std::filesystem;
using harness::CommandContext;
using harness::doneReply;
using harness::refusedReply;
using harness::Reply;

// The file's bytes, or nullopt (it cannot be read).
std::optional<std::vector<std::uint8_t>> readFile(const std::string& path) {
    std::error_code ec;
    if (!fs::is_regular_file(calcu::files::toPath(path), ec)) return std::nullopt;
    return calcu::files::readBytes(calcu::files::toPath(path));
}

std::string hex(std::uint64_t v, int digits) {
    char b[24];
    std::snprintf(b, sizeof b, "%0*llx", digits, static_cast<unsigned long long>(v));
    return b;
}

machine::Machine* machineOf(CommandContext& c) { return c.host.session().context().machine(); }

Reply noMachine() { return refusedReply(sessions::kNoMachine); }
Reply notInThisRun() { return refusedReply("This command needs a run of calcu; it is not offered through attach."); }

// ── serial ──────────────────────────────────────────────────────────────

void addText(std::vector<std::string>& lines, const std::string& title, const std::vector<std::uint8_t>& bytes) {
    lines.push_back(title + ": " + std::to_string(bytes.size()) + " bytes");
    const std::string text = printableBytes(bytes.data(), bytes.size());
    if (text.empty()) return;
    std::size_t from = 0;
    for (;;) {   // one reply line per line of the text (a line end stands as it is)
        const std::size_t nl = text.find('\n', from);
        lines.push_back("| " + text.substr(from, nl == std::string::npos ? std::string::npos : nl - from));
        if (nl == std::string::npos || nl + 1 == text.size()) break;
        from = nl + 1;
    }
}

Reply serialCmd(CommandContext& c, const SharpHarnessParts& parts) {
    std::vector<std::string> w = harness::words(c.line.argText);
    const char* usage = "usage: c1600 serial ce158|rs232c feed <file> [hold=<n>] | capture <file> | link | report";
    if (w.size() < 2 || (w[0] != "ce158" && w[0] != "rs232c")) return refusedReply(usage);
    SerialScriptsPart* serial = parts.serial ? parts.serial() : nullptr;
    SharpAppPart* app = parts.app ? parts.app() : nullptr;
    if (!serial || !app || !serial->attached()) return notInThisRun();
    const std::string& port = w[0];
    const std::string& what = w[1];
    // The port of the running machine, or none; nothing waits for a later machine.
    if (!serial->port(port))
        return refusedReply(port == "ce158" ? "The machine has no CE-158." : "The machine has no RS-232C port: only the PC-1600 has one.");
    const bool linked = app->serialLinked(serialLinkFile(port));
    if (what == "feed") {
        if (w.size() < 3 || w.size() > 4) return refusedReply(usage);
        std::uint64_t hold = 0;
        if (w.size() == 4) {
            const std::string& h = w[3];
            if (h.rfind("hold=", 0) != 0 || h.size() == 5 || h.find_first_not_of("0123456789", 5) != std::string::npos)
                return refusedReply("hold= takes a number of character times.");
            hold = std::stoull(h.substr(5));
        }
        if (linked) return refusedReply("The port has a host link; feed and capture are refused for it.");
        auto bytes = readFile(w[2]);
        if (!bytes) return refusedReply("The file " + w[2] + " cannot be read.");
        serial->feed(port, std::move(*bytes), hold);
        return doneReply();
    }
    if (what == "capture") {
        if (w.size() != 3) return refusedReply(usage);
        if (linked) return refusedReply("The port has a host link; feed and capture are refused for it.");
        if (std::optional<std::string> refused = serial->capture(port, w[2])) return refusedReply(*refused);
        return doneReply();
    }
    if (w.size() != 2) return refusedReply(usage);
    if (what == "link") {
        const std::string path = app->requestSerialLink(serialLinkFile(port));
        if (path.empty()) return refusedReply("This host has no pseudo-terminals: the port gets no host link.");
        harness::Value v = harness::Value::object();
        v.set("path", path);
        return doneReply(std::move(v), {"path: " + path});
    }
    if (what == "report") {
        const SerialScriptsPart::Report r = serial->report(port);
        std::vector<std::string> lines;
        lines.push_back("speed: " + (r.baud ? std::to_string(r.baud) + " baud" : std::string("not set")));
        lines.push_back("bits: " + (r.bitsPerChar ? std::to_string(*r.bitsPerChar) : std::string("not set")));
        lines.push_back(std::string("used: ") + (r.used ? "yes" : "no"));
        lines.push_back(std::string("host link: ") + (linked ? "yes" : "no"));
        lines.push_back("received: " + std::to_string(r.taken) + " of " + std::to_string(r.fed) + " bytes fed");
        addText(lines, "sent", r.sent);
        harness::Value v = harness::Value::object();
        v.set("baud", static_cast<unsigned>(r.baud));
        v.set("used", r.used);
        v.set("taken", static_cast<unsigned long long>(r.taken));
        v.set("fed", static_cast<unsigned long long>(r.fed));
        v.set("sent", printableBytes(r.sent.data(), r.sent.size()));
        if (port == "ce158") {
            addText(lines, "printer", r.printer);
            v.set("printer", printableBytes(r.printer.data(), r.printer.size()));
        }
        return doneReply(std::move(v), std::move(lines));
    }
    return refusedReply(usage);
}

// ── call ────────────────────────────────────────────────────────────────

std::vector<std::string> registerLines(CommandContext& c, const std::string& target, harness::Value& out) {
    std::vector<std::string> lines;
    const sessions::ReplyMessage r =
        c.host.ask(sessions::Request{debugger::kRegistersRequest, sessions::Value::object({{"target", target}})});
    if (!r.done || !r.result) return lines;
    const sessions::Value v = r.result->toValue();
    const sessions::Value* regs = v.find("registers");
    if (!regs || !regs->elements()) return lines;
    for (const auto& reg : *regs->elements()) {
        const sessions::Value* n = reg.find("name");
        const sessions::Value* x = reg.find("value");
        const sessions::Value* b = reg.find("bits");
        if (!n || !n->string()) continue;
        const int bits = b && b->integer() ? static_cast<int>(*b->integer()) : 16;
        const std::uint64_t value = x && x->integer() ? static_cast<std::uint64_t>(*x->integer()) : 0;
        const std::string h = "0x" + hex(value, std::max(1, (bits + 3) / 4));
        lines.push_back(*n->string() + " = " + h);
        out.set(*n->string(), h);
    }
    return lines;
}

Reply callCmd(CommandContext& c) {
    const std::vector<std::string> w = harness::words(c.line.argText);
    const char* usage = "usage: c1600 call <target> <address> [timeout=<duration>]";
    if (w.size() < 2 || w.size() > 3) return refusedReply(usage);
    machine::Machine* m = machineOf(c);
    if (!m) return noMachine();
    std::int64_t timeoutUs = 10'000'000;   // 10 s of emulated time
    if (w.size() == 3) {
        if (w[2].rfind("timeout=", 0) != 0) return refusedReply(usage);
        std::string error;
        const auto us = formats::parseDuration(w[2].substr(8), &error);
        if (!us) return refusedReply("timeout= takes a duration: " + error);
        timeoutUs = *us;
    }
    const auto address = formats::parseNumber(w[1]);
    if (!address || *address < 0 || *address > 0xFFFF) return refusedReply("The address " + w[1] + " is no address of 16 bits.");
    if (!c.host.session().machineSession().paused()) return refusedReply("The machine is not paused (pause first).");
    // The target as the debugger names it, any case.
    std::string target;
    for (const machine::DebugTargetId& t : m->debugTargets()) {
        std::string a = t.value, b = w[0];
        std::transform(a.begin(), a.end(), a.begin(), [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
        std::transform(b.begin(), b.end(), b.begin(), [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
        if (a == b) target = t.value;
    }
    sharp::RoutineCall* call = calcu::machine::first<sharp::RoutineCall>(*m);
    if (target.empty() || !call || !call->call(target, static_cast<std::uint16_t>(*address)))
        return refusedReply("The machine has no debug target " + w[0] + ".");
    const machine::TickRate rate = m->descriptor().tickRate;
    const machine::Ticks before = m->tickCount();
    const machine::Ticks within = harness::ticksFor(timeoutUs, rate);
    // The debugger's step-out: until the routine the target is in has returned.
    sessions::Value::Object args{{"level", "cpu"}, {"count", 1}, {"kind", "out"}, {"target", target}};
    const sessions::ReplyMessage r =
        c.host.command(sessions::Command{debugger::kStepCommand, sessions::Value(std::move(args))}, "timeout", within);
    bool timedOut = false;
    if (!r.done) {
        if (r.reason != "timeout") return refusedReply(r.reason);
        timedOut = true;   // past the timeout: paused, and the reply says so
        c.host.command(sessions::Command{debugger::kPauseCommand, sessions::Value::object({{"level", "cpu"}})});
    }
    machine::Machine* after = machineOf(c);
    const machine::Ticks ran = after ? after->tickCount() - before : 0;
    harness::Value v = harness::Value::object();
    harness::Value regs = harness::Value::object();
    std::vector<std::string> lines{std::string("returned: ") + (timedOut ? "no, timeout" : "yes")};
    for (std::string& l : registerLines(c, target, regs)) lines.push_back(std::move(l));
    const harness::Decimal s = harness::secondsOf(ran, rate);
    lines.push_back("ticks: " + std::to_string(ran));
    lines.push_back("seconds: " + harness::toText(s));
    v.set("returned", !timedOut);
    v.set("registers", std::move(regs));
    v.set("ticks", static_cast<unsigned long long>(ran));
    v.set("seconds", s);
    return doneReply(std::move(v), std::move(lines));
}

// The BASIC program of an SC61860 model into a file: a CSAVE tape image (ID
// 70) for .tap, else a listing.
Reply saveBasicCmd(CommandContext& c) {
    const std::vector<std::string> w = harness::words(c.line.argText);
    if (w.size() != 1) return refusedReply("usage: c1600 save-basic <file.bas|file.tap>");
    machine::Machine* m = c.host.session().context().machine();
    if (!m) return refusedReply(sessions::kNoMachine);
    if (!isSc61860(m->model()))
        return refusedReply("save-basic is not for the " + m->model().value + "; list-basic lists its program.");
    std::string why;
    auto lines = c1403::listProgram(*m, &why);
    if (!lines) return refusedReply(why);
    std::string text;
    for (const std::string& line : *lines) text += line + "\n";
    std::vector<std::uint8_t> bytes(text.begin(), text.end());
    if (opening::lowerAscii(w[0]).ends_with(".tap")) {
        std::string name = files::toPath(w[0]).stem().string();
        if (name.size() > 7) name.resize(7);
        bytes = c1403::program::tapeImage(text, name, &why, machine::first<c1403::ProgramMemory>(*m)->basic());
        if (bytes.empty()) return refusedReply(why);
    }
    std::ofstream out(files::toPath(w[0]), std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!out) return refusedReply("The file " + w[0] + " cannot be written.");
    return doneReply();
}

} // namespace

void addSharpHarnessCommands(harness::CommandRegistry& r, SharpHarnessParts parts) {
    r.addProduct("c1600", "serial", [parts](CommandContext& c) { return serialCmd(c, parts); },
                 "serial ce158|rs232c feed <file> [hold=<n>] | capture <file> | link | report  a serial port's peer");
    r.addProduct("c1600", "call", callCmd,
                 "call <target> <address> [timeout=<duration>]  run a routine until it returns (machine paused)");
    r.addProduct("c1600", "save-basic", saveBasicCmd,
                 "save-basic <file>  the BASIC program of a PC-14xx or PC-1360 into a listing, or a tape image (.tap)");
}

} // namespace cu1600
