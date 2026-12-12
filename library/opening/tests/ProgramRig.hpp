#pragma once
#include "TempFolder.hpp"
#include "TestProduct.hpp"
#include "harness/HarnessHost.hpp"
#include "harness/Run.hpp"
#include "opening/OpenRequest.hpp"
#include "opening/ProgramLoader.hpp"
#include "opening/ProgramPart.hpp"
#include "sessions/Args.hpp"
#include <cctype>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

// The rig of the program tests: the harness's test product
// (library/harness/tests/TestProduct.hpp, test-seg) with a program loader
// made for the tests, so that the library's parts wire it as a product's.
// It runs in virtual time, where an operation ends within its call; the
// refusals while one runs are tested on the paced media fixture.
//
// The test loader's files are text:
//   `10 …`          a listing (basic-program)
//   `BAS…`          tokenized BASIC (basic-program)
//   `COD…`          code with a header (machine-code-program); with `start`
//                   in it the header names where to start: its starting
//                   command is `2`, a key of test-seg
//   `RAW…`          headerless code, machine-code-program only in a `.bin`;
//                   it needs an address
// Its assembler (with `assembles`) takes a source of lines: `inc <file>`
// reads <file> beside the source in its place, `err` does not assemble,
// `use <text>` is a `.usage` line, any other line is copied; the loadable file is `COD ` and those lines, named
// as the source with `.prg` for `.asm`; with debug info also the plain file
// (`RAW `, `.bin`) and the `.dbg.json` that names both, as cuasm writes them.
//   `TAPE\n` + programs separated by `\n--\n`: a container (`file`)
//   other printable text: plain text; anything else: "a picture"
// Loading BASIC with `bad` in it is refused.
// An address is `&` and hex; above &F000 the code does not fit.

namespace calcu::opening::test {

class TestLoader final : public ProgramLoader {
public:
    Capabilities caps{true};
    bool assembles = false;
    std::vector<std::string> basicLoaded, codeLoaded;   // what each was given, as text
    mutable std::vector<std::string> assembled;        // the sources' paths, as the assembler was given them

    static std::string text(const ProgramBytes& b) { return std::string(b.begin(), b.end()); }
    static bool tape(const std::string& s) { return s.rfind("TAPE\n", 0) == 0; }
    static std::vector<std::string> programsOf(const std::string& s) {
        std::vector<std::string> out;
        std::string rest = s.substr(5);
        for (std::size_t at; (at = rest.find("\n--\n")) != std::string::npos; rest = rest.substr(at + 4))
            out.push_back(rest.substr(0, at));
        if (!rest.empty()) out.push_back(rest);
        return out;
    }
    static ProgramBytes bytes(const std::string& s) { return ProgramBytes(s.begin(), s.end()); }

    Capabilities capabilities() const override { return caps; }

    ProgramClass classify(const ProgramBytes& b) const override {
        const std::string s = text(b);
        if (s.empty()) return {ProgramForm::Empty, {}};
        if (s.rfind("BAS", 0) == 0) return {ProgramForm::Tokenized, {}};
        if (s.rfind("COD", 0) == 0 || s.rfind("RAW", 0) == 0) return {ProgramForm::Code, {}};
        if (std::isdigit(static_cast<unsigned char>(s[0]))) return {ProgramForm::Listing, {}};
        for (char c : s)
            if (!std::isprint(static_cast<unsigned char>(c)) && c != '\n') return {ProgramForm::Other, "a picture"};
        return {ProgramForm::Other, "plain text"};
    }

    ProgramKind kindOf(const ProgramBytes& b, std::string_view name) const override {
        const std::string s = text(b);
        if (tape(s)) {
            const auto programs = programsOf(s);
            return programs.empty() ? ProgramKind::Basic : kindOf(bytes(programs.front()), name);
        }
        switch (classify(b).form) {
            case ProgramForm::Listing:
            case ProgramForm::Tokenized: return ProgramKind::Basic;
            case ProgramForm::Code:
                return s.rfind("COD", 0) == 0 || (name.size() > 4 && name.substr(name.size() - 4) == ".bin")
                           ? ProgramKind::MachineCode
                           : ProgramKind::None;
            default: return ProgramKind::None;
        }
    }

    ProgramKindReply describe(const ProgramBytes& b, std::string_view name) const override {
        ProgramKindReply r;
        r.program = std::string(programKindName(kindOf(b, name)));
        const std::string s = text(b);
        r.kind = tape(s) ? "tape" : formOf(b);
        if (tape(s))
            for (const std::string& p : programsOf(s)) {
                r.tapeFiles.push_back("P" + std::to_string(r.tapeFiles.size() + 1));
                r.tapeKinds.push_back(formOf(bytes(p)));
                r.tapePrograms.push_back(std::string(programKindName(kindOf(bytes(p), ".bin"))));
            }
        return r;
    }

    std::variant<ProgramBytes, std::string> image(const ProgramBytes& b, int file) const override {
        const std::string s = text(b);
        if (!tape(s)) {
            if (file > 1) return "There is no file " + std::to_string(file) + ".";
            return b;
        }
        const auto programs = programsOf(s);
        if (programs.empty()) return std::string("The tape holds no file.");
        const std::size_t n = file == 0 ? 0 : static_cast<std::size_t>(file - 1);
        if (n >= programs.size()) return "There is no file " + std::to_string(file) + ".";
        return bytes(programs[n]);
    }

    std::string loadBasic(machine::Machine&, const ProgramBytes& image, applog::AppLog& log) override {
        const std::string s = text(image);
        if (s.find("bad") != std::string::npos) return "It is damaged.";
        log.warn("loaded as BASIC: " + s);
        basicLoaded.push_back(s);
        return {};
    }

    // What was loaded last, line by line; `unreadable` in it is refused.
    std::variant<std::vector<std::string>, std::string> listBasic(machine::Machine&) const override {
        std::vector<std::string> lines;
        if (basicLoaded.empty()) return lines;
        if (basicLoaded.back().find("unreadable") != std::string::npos) return std::string("It can't be read.");
        std::istringstream in(basicLoaded.back());
        for (std::string line; std::getline(in, line);) lines.push_back(line);
        return lines;
    }

    std::variant<CodeChoice, std::string> codeChoice(const sessions::Value& a) const override {
        CodeChoice c;
        const std::string t = sessions::textArg(a, "address");
        if (!t.empty()) {
            if (t.size() < 2 || t[0] != '&' || t.find_first_not_of("0123456789ABCDEFabcdef", 1) != std::string::npos)
                return std::string("Not a hex address.");
            c.address = static_cast<std::uint32_t>(std::stoul(t.substr(1), nullptr, 16));
        }
        if (a.find("length")) c.length = static_cast<std::size_t>(sessions::truncatedIntegerArg(a, "length", 0));
        return c;
    }

    CodePlanReply planCode(machine::Machine&, const ProgramBytes& image, const CodeChoice& c) override {
        CodePlanReply r;
        r.length = image.size();
        r.placeholder = "hex, e.g. &0100";
        if (raw(image) && !c.address) {
            r.needsAddress = true;
            r.proposed = "&0100";
            return r;
        }
        if (c.address && *c.address > 0xF000) r.refusal = "It does not fit.";
        else r.where = "at &" + hex(c.address.value_or(0x200));
        return r;
    }

    std::variant<CodeLoaded, std::string> loadCode(machine::Machine&, const ProgramBytes& image,
                                                   const CodeChoice& c) override {
        if (raw(image) && !c.address) return std::string("It needs an address.");
        if (c.address && *c.address > 0xF000) return std::string("It does not fit.");
        const std::string s = text(image);
        codeLoaded.push_back(s + (c.address ? " @" + hex(*c.address) : std::string()) +
                             (c.length ? " #" + std::to_string(*c.length) : std::string()));
        CodeLoaded out;
        out.reply.summary = "Loaded " + std::to_string(image.size()) + " bytes";
        out.reply.range = "&" + hex(c.address.value_or(0x200));
        out.reply.callCommand = "2";
        if (s.find("start") != std::string::npos) out.startCommand = "2";
        return out;
    }

    std::optional<Assembly> assemble(const std::string& path, std::string_view formats, bool debug,
                                     const SourceRead& read, const AssemblySettings& settings) const override {
        if (!assembles) return std::nullopt;
        const std::vector<std::string>& defines = settings.defines;
        std::string call = path + " " + std::string(formats) + (debug ? " debug" : "");
        for (const std::string& d : defines) call += " -D " + d;
        if (!settings.machine.empty()) call += " --machine " + settings.machine;
        static constexpr const char* kSlots[3] = {"mem", "mem1", "mem2"};
        for (std::size_t i = 0; i < settings.mem.size(); ++i)
            if (!settings.mem[i].empty()) call += std::string(" --") + kSlots[i] + " " + settings.mem[i];
        assembled.push_back(call);
        // `def NAME` is cuasm's `NAME ?= 0`: the line becomes NAME=<value>.
        std::set<std::string> used;
        const auto defined = [&](const std::string& name) {
            for (const std::string& d : defines)
                if (d.rfind(name + "=", 0) == 0) {
                    used.insert(name);
                    return d;
                }
            return name + "=0";
        };
        Assembly a;
        const std::string dir = path.substr(0, path.rfind('/') + 1);
        const std::string stem = path.substr(0, path.size() - 4);
        const auto source = read(path);
        if (!source) {
            a.rendered = path + ": error: not found\n";
            return a;
        }
        std::string body, line;
        int lineNo = 0, errors = 0;   // every `err` line an error, as cuasm prints it (the line under it)
        const std::string text = TestLoader::text(*source) + "\n";
        for (char c : text) {
            if (c != '\n') {
                line += c;
                continue;
            }
            ++lineNo;
            if (line == "err") {
                a.rendered += path + ":" + std::to_string(lineNo) + ":1: error: `err` is no instruction\n    " +
                              std::to_string(lineNo) + " | err: error: in the line itself\n";
                ++errors;
                line.clear();
                continue;
            }
            if (line.rfind("inc ", 0) == 0) {
                const auto inc = read(dir + line.substr(4));
                if (!inc) {
                    a.rendered += path + ":1:5: error: " + line.substr(4) + " not found\n";
                    return a;
                }
                body += TestLoader::text(*inc);
            } else if (line.rfind("def ", 0) == 0) {
                body += defined(line.substr(4));
            } else if (line.rfind("use ", 0) == 0) {
                a.usage.push_back(line.substr(4));
            } else if (!line.empty()) {
                body += line;
            }
            line.clear();
        }
        if (errors) {
            a.rendered += "test: " + std::to_string(errors) + " error" + (errors == 1 ? "" : "s") + "; nothing written\n";
            return a;
        }
        a.ok = true;
        for (const std::string& d : defines) {
            const std::string name = d.substr(0, d.find('='));
            if (!used.count(name)) {
                const std::string why = "-D " + name + ": the source has no `" + name + " ?= …`";
                a.diagnostics.push_back({"warning", "", 0, why});
                a.rendered += "warning: " + why + "\n";
            }
        }
        a.files.push_back({stem + ".prg", bytes("COD " + body)});
        if (debug) {   // as cuasm: the plain file too, which the debug info names
            const std::string name = stem.substr(stem.rfind('/') + 1);
            a.files.push_back({stem + ".bin", bytes("RAW " + body)});
            a.files.push_back({stem + ".dbg.json", bytes(R"({"outputs": [{"file": ")" + name +
                                                         R"(.bin", "loadable": {"file": ")" + name + R"(.prg"}}]})")});
        }
        return a;
    }

private:
    static bool raw(const ProgramBytes& b) { return text(b).rfind("RAW", 0) == 0; }
    static std::string hex(std::uint32_t v) {
        static const char* digits = "0123456789ABCDEF";
        std::string out;
        for (int shift = 12; shift >= 0; shift -= 4) out += digits[(v >> shift) & 0xF];
        return out;
    }
    std::string formOf(const ProgramBytes& b) const {
        switch (classify(b).form) {
            case ProgramForm::Empty: return "empty";
            case ProgramForm::Listing: return "listing";
            case ProgramForm::Tokenized: return "tokenized";
            case ProgramForm::Code: return text(b).rfind("RAW", 0) == 0 ? "raw" : "code";
            case ProgramForm::Other: break;
        }
        return "other";
    }
};

struct ProgramRig {
    TestLoader loader;
    calcu::harness::test::TestProduct product;
    std::unique_ptr<calcu::harness::Server> server;
    calcu::testing::TempFolder folder{"calcu-program-tests"};

    // Without a loader (`withLoader` false) the product has none.
    explicit ProgramRig(ProgramLoader::Capabilities caps = {true}, bool withLoader = true) {
        loader.caps = caps;
        if (withLoader) product.programLoader = &loader;
        std::string error;
        server = calcu::harness::Server::start(product, {}, &error);
        if (!server) return;
        if (auto* part = product.libraryParts().program()) part->setIdleBound(0.05);
    }
    sessions::AppSession& session() { return server->host().session(); }
    calcu::harness::HarnessHost& host() { return server->host(); }
    // The reply to a harness line, as written.
    std::string line(const std::string& l) { return server->line(l).text; }
    // A file in the rig's folder; its path.
    std::string write(const std::string& name, const std::string& content) {
        folder.write(name, content);
        return folder / name;
    }
    sessions::ReplyMessage command(const sessions::CommandName& name, sessions::Value args) {
        return host().command(sessions::Command{name, std::move(args)});
    }
    sessions::ReplyMessage ask(const sessions::RequestName& name, sessions::Value args) {
        return host().ask(sessions::Request{name, std::move(args)});
    }
    // `open` by a way with a window.
    sessions::ReplyMessage drop(const std::string& name, const std::string& content) {
        OpenRequest r{{OpenedFile{name, folder / name, TestLoader::bytes(content)}}, Way::Drop};
        return command(kOpenCommand, r.toValue());
    }
};

// The arguments of a program call: the file's bytes and name, and more.
inline sessions::Value programArgs(const std::string& content, const std::string& name = "a.bas",
                                   sessions::Value::Object more = {}) {
    sessions::Value::Object o{{"bytes", sessions::Value(sessions::Value::Bytes(TestLoader::bytes(content)))},
                              {"name", sessions::Value(name)}};
    for (auto& m : more) o.push_back(std::move(m));
    return sessions::Value(std::move(o));
}

} // namespace calcu::opening::test
