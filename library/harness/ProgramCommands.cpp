// The harness commands of a product's program loader. Those that take a
// file are each the session request or command of opening::ProgramPart with
// the file's bytes, its path as the name and its absolute path (an assembly
// source's includes are read beside it); `list-basic` asks the loader:
//   program-kind <file>
//   load-basic <file> [<n>]
//   load-code <file> [<n>] [address=<a>] [length=<l>] [<option>=<value>…] [run]
//   list-basic
// `<n>` is a container's program (from 1); `length=` where the loader takes
// a length, the options its own code options (ProgramLoader::Capabilities).
#include "files/Files.hpp"
#include "harness/Commands.hpp"
#include "harness/HarnessHost.hpp"
#include "opening/ProgramPart.hpp"
#include "sessions/AppSession.hpp"
#include "sessions/LibraryTopics.hpp"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <system_error>

namespace calcu::harness {

namespace {

using opening::ProgramLoader;
using opening::ProgramLoaders;

std::string hexAddress(std::uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "&%X", v);
    return b;
}

std::string usageOf(const ProgramLoader::Capabilities& can, bool code) {
    if (!code) return "load-basic <file> [<n>]";
    std::string u = "load-code <file> [<n>] [address=<a>]";
    if (can.takesLength) u += " [length=<l>]";
    for (const ProgramLoader::CodeOption& o : can.codeOptions) u += " [" + o.key + "=<" + o.values + ">]";
    return u + " [run]";
}

// The file and its arguments, as the session's call takes them.
struct LoaderArgs {
    sessions::Value args;
    std::string error;
};
LoaderArgs loaderArgs(const std::string& argText, const ProgramLoader::Capabilities& can, bool code) {
    LoaderArgs out;
    const std::vector<std::string> w = words(argText);
    if (w.empty()) {
        out.error = "usage: " + usageOf(can, code);
        return out;
    }
    const auto bytes = files::readBytes(files::toPath(w[0]));
    if (!bytes) {
        out.error = "The file " + w[0] + " cannot be read.";
        return out;
    }
    std::error_code ec;
    const std::filesystem::path absolute = std::filesystem::absolute(files::toPath(w[0]), ec);
    sessions::Value::Object o{{"bytes", sessions::Value(*bytes)}, {"name", sessions::Value(w[0])}};
    if (!ec) o.push_back({"path", sessions::Value(files::fromPath(absolute))});
    const auto option = [&can](const std::string& key) {
        return std::any_of(can.codeOptions.begin(), can.codeOptions.end(),
                           [&key](const ProgramLoader::CodeOption& c) { return c.key == key; });
    };
    for (std::size_t i = 1; i < w.size(); ++i) {
        const std::string& a = w[i];
        if (a.find_first_not_of("0123456789") == std::string::npos) {
            o.push_back({"file", sessions::Value(std::stoll(a))});
            continue;
        }
        const std::size_t eq = a.find('=');
        const std::string key = eq == std::string::npos ? a : a.substr(0, eq);
        const std::string value = eq == std::string::npos ? std::string() : a.substr(eq + 1);
        if (code && a == "run") {
            o.push_back({"run", sessions::Value(true)});
        } else if (code && eq != std::string::npos && key == "address") {
            o.push_back({"address", sessions::Value(value)});
        } else if (code && eq != std::string::npos && key == "length" && can.takesLength) {
            if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos) {
                out.error = "length= takes a number of bytes";
                return out;
            }
            o.push_back({"length", sessions::Value(std::stoll(value))});
        } else if (code && eq != std::string::npos && option(key)) {
            o.push_back({key, sessions::Value(value)});
        } else {
            out.error = "unknown argument " + a;
            return out;
        }
    }
    out.args = sessions::Value(std::move(o));
    return out;
}

Reply programKindCmd(CommandContext& c) {
    const std::vector<std::string> w = words(c.line.argText);
    if (w.size() != 1) return refusedReply("usage: program-kind <file>");
    const auto bytes = files::readBytes(files::toPath(w[0]));
    if (!bytes) return refusedReply("The file " + w[0] + " cannot be read.");
    const sessions::ReplyMessage r =
        c.host.ask(sessions::Request{opening::kProgramKindRequest,
                                       sessions::Value::object({{"bytes", *bytes}, {"name", w[0]}})});
    if (!r.done) return refusedReply(r.reason);
    const auto* k = sessions::payloadAs<opening::ProgramKindReply>(r.result);
    if (!k) return doneReply();
    std::vector<std::string> lines{"kind: " + k->kind};
    Value v = Value::object();
    v.set("kind", k->kind);
    if (k->hasHeader) {
        const bool code = k->program == opening::programKindName(opening::ProgramKind::MachineCode);
        if (!k->headerName.empty()) lines.push_back("name: " + k->headerName);
        if (code) lines.push_back("load: " + hexAddress(k->loadAddress));
        if (k->bank != 0) lines.push_back("bank: " + std::to_string(k->bank));
        lines.push_back("length: " + std::to_string(k->length));
        if (code) lines.push_back("start: " + (k->start ? hexAddress(k->start) : std::string("none")));
        v.set("name", k->headerName);
        v.set("load", static_cast<long long>(k->loadAddress));
        v.set("bank", k->bank);
        v.set("length", static_cast<unsigned long long>(k->length));
        v.set("start", static_cast<long long>(k->start));
    }
    if (!k->looksLike.empty()) {
        lines.push_back("looks-like: " + k->looksLike);
        v.set("looksLike", k->looksLike);
    }
    if (k->damaged) lines.push_back("damaged: yes");
    if (!k->words.empty()) {
        lines.push_back("words: " + k->words);
        v.set("words", k->words);
    }
    Value files = Value::array();
    for (std::size_t i = 0; i < k->tapeFiles.size(); ++i) {
        lines.push_back("file " + std::to_string(i + 1) + ": " + k->tapeFiles[i]);
        files.push(k->tapeFiles[i]);
    }
    if (!k->tapeFiles.empty()) v.set("files", std::move(files));
    return doneReply(std::move(v), std::move(lines));
}

Reply loadBasicCmd(CommandContext& c, const ProgramLoader::Capabilities& can) {
    LoaderArgs a = loaderArgs(c.line.argText, can, false);
    if (!a.error.empty()) return refusedReply(a.error);
    return fromSessionReply(c.host.command(sessions::Command{opening::kLoadBasicCommand, std::move(a.args)}));
}

Reply loadCodeCmd(CommandContext& c, const ProgramLoader::Capabilities& can) {
    LoaderArgs a = loaderArgs(c.line.argText, can, true);
    if (!a.error.empty()) return refusedReply(a.error);
    const sessions::ReplyMessage r = c.host.command(sessions::Command{opening::kLoadCodeCommand, std::move(a.args)});
    if (!r.done) return refusedReply(r.reason);
    const auto* l = sessions::payloadAs<opening::CodeLoadedReply>(r.result);
    if (!l) return doneReply();
    std::vector<std::string> lines{"range: " + l->range};
    Value v = Value::object();
    v.set("range", l->range);
    if (!l->area.empty()) {
        lines.push_back("area: " + l->area);
        lines.push_back("bank: " + std::to_string(l->bank));
        v.set("area", l->area);
        v.set("bank", l->bank);
    }
    lines.push_back("new: " + (l->newCommand.empty() ? std::string("none") : l->newCommand));
    lines.push_back("new-note: " + l->newNote);
    lines.push_back("start: " + l->callCommand);
    lines.push_back("start-note: " + l->callNote);
    v.set("new", l->newCommand);
    v.set("newNote", l->newNote);
    v.set("start", l->callCommand);
    v.set("startNote", l->callNote);
    Value usage = Value::array();
    for (const std::string& u : l->usage) {
        lines.push_back("start-usage: " + u);
        usage.push(u);
    }
    v.set("usage", std::move(usage));
    Value warnings = Value::array();
    for (const std::string& w : l->warnings) {
        lines.push_back("warning: " + w);
        warnings.push(w);
    }
    v.set("warnings", std::move(warnings));
    lines.push_back(std::string("started: ") + (l->started ? "yes" : "no"));
    v.set("started", l->started);
    return doneReply(std::move(v), std::move(lines));
}

Reply listBasicCmd(CommandContext& c, const ProgramLoaders& loaders) {
    if (!c.line.argText.empty()) return refusedReply("usage: list-basic");
    machine::Machine* m = c.host.session().context().machine();
    if (!m) return refusedReply(sessions::kNoMachine);
    auto listed = loaders.forModel(m->model()).listBasic(*m);
    if (const auto* why = std::get_if<std::string>(&listed)) return refusedReply(*why);
    auto& lines = std::get<std::vector<std::string>>(listed);
    Value v = Value::array();
    for (const std::string& line : lines) v.push(line);
    return doneReply(std::move(v), std::move(lines));
}

} // namespace

void addProgramCommands(CommandRegistry& r, const ProgramLoaders& loaders) {
    const ProgramLoader::Capabilities can = loaders.now().capabilities();
    r.add("program-kind", programKindCmd, "program-kind <file>  what a program file is");
    r.add("load-basic", [&loaders](CommandContext& c) { return loadBasicCmd(c, loaders.now().capabilities()); },
          usageOf(can, false) + "  load a BASIC program");
    r.add("load-code", [&loaders](CommandContext& c) { return loadCodeCmd(c, loaders.now().capabilities()); }, usageOf(can, true) + "  load machine code");
    r.add("list-basic", [&loaders](CommandContext& c) { return listBasicCmd(c, loaders); },
          "list-basic  the BASIC program as listing lines");
}

} // namespace calcu::harness
