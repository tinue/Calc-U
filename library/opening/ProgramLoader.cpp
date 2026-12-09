#include "opening/ProgramLoader.hpp"

#include "sessions/Args.hpp"
#include <cctype>

namespace calcu::opening {

using sessions::Value;

namespace {

Value strings(const std::vector<std::string>& v) {
    Value::Array a;
    for (const std::string& s : v) a.push_back(Value(s));
    return Value(std::move(a));
}

} // namespace

std::string_view programKindName(ProgramKind k) {
    switch (k) {
        case ProgramKind::Basic: return "basic-program";
        case ProgramKind::MachineCode: return "machine-code-program";
        case ProgramKind::None: break;
    }
    return "";
}

std::string programRefusal(std::string_view name, const std::string& reason) {
    return name.empty() ? reason : std::string(name) + ": " + reason;
}

std::optional<std::uint32_t> parseHexAddress(std::string_view text) {
    std::size_t i = 0, n = text.size();
    while (i < n && std::isspace(static_cast<unsigned char>(text[i]))) i++;
    while (n > i && std::isspace(static_cast<unsigned char>(text[n - 1]))) n--;
    if (i < n && (text[i] == '&' || text[i] == '$')) i++;
    else if (n - i >= 2 && text[i] == '0' && (text[i + 1] == 'x' || text[i + 1] == 'X')) i += 2;
    if (i == n || n - i > 6) return std::nullopt;
    std::uint32_t v = 0;
    for (; i < n; i++) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (!std::isxdigit(c)) return std::nullopt;
        v = v * 16 + static_cast<std::uint32_t>(std::isdigit(c) ? c - '0' : std::toupper(c) - 'A' + 10);
    }
    if (v > 0xFFFF) return std::nullopt;
    return v;
}

std::string addressArg(const Value& args, CodeChoice& c) {
    const std::string text = sessions::textArg(args, "address");
    if (text.find_first_not_of(" \t") == std::string::npos) return {};
    const std::optional<std::uint32_t> a = parseHexAddress(text);
    if (!a) return "Not a hex address (&0000-&FFFF).";
    c.address = *a;
    return {};
}

Value ProgramKindReply::toValue() const {
    return Value::object({{"program", program},
                          {"kind", kind},
                          {"words", words},
                          {"looksLike", looksLike},
                          {"damaged", damaged},
                          {"hasHeader", hasHeader},
                          {"headerName", headerName},
                          {"loadAddress", static_cast<std::int64_t>(loadAddress)},
                          {"bank", bank},
                          {"length", static_cast<std::int64_t>(length)},
                          {"start", static_cast<std::int64_t>(start)},
                          {"tapeFiles", strings(tapeFiles)},
                          {"tapeKinds", strings(tapeKinds)},
                          {"tapePrograms", strings(tapePrograms)}});
}

Value CodePlanReply::toValue() const {
    return Value::object({{"refusal", refusal},
                          {"needsAddress", needsAddress},
                          {"proposed", proposed},
                          {"placeholder", placeholder},
                          {"length", static_cast<std::int64_t>(length)},
                          {"cpu", cpu},
                          {"cpuNote", cpuNote},
                          {"where", where}});
}

void noStartGiven(CodeLoadedReply& r, std::string_view firstByte) {
    r.callNote = r.callCommand.empty()
                     ? std::string()
                     : "The first byte is at " + std::string(firstByte) + ", maybe " + r.callCommand + " does work.";
    r.callCommand.clear();
}

namespace {

// `text` in lines of at most `columns`, broken at spaces, each line after
// `indent`; a word longer than a line stands alone.
void wrapped(std::vector<std::string>& out, const std::string& indent, const std::string& text, std::size_t columns) {
    const std::size_t room = columns > indent.size() + 20 ? columns - indent.size() : 20;
    std::string line;
    std::size_t i = 0;
    while (i < text.size()) {
        const std::size_t next = text.find(' ', i);
        const std::string word = text.substr(i, next == std::string::npos ? std::string::npos : next - i);
        i = next == std::string::npos ? text.size() : next + 1;
        if (word.empty()) continue;
        if (!line.empty() && line.size() + 1 + word.size() > room) {
            out.push_back(indent + line);
            line.clear();
        }
        line += (line.empty() ? "" : " ") + word;
    }
    if (!line.empty()) out.push_back(indent + line);
}

std::vector<std::string> startLines(const CodeLoadedReply& r) {
    if (!r.usage.empty()) {
        if (!r.started) return r.usage;
        std::vector<std::string> lines{"It should have started automatically."};
        lines.insert(lines.end(), r.usage.begin(), r.usage.end());
        return lines;
    }
    if (r.callCommand.empty())
        return {"No start address is given. Check the documentation of the program for start instructions.", r.callNote};
    if (r.started)
        return {"It should have started automatically with " + r.callCommand +
                (r.callNote.empty() ? std::string(".") : " (" + r.callNote + ").")};
    return {r.callCommand, r.callNote};
}

} // namespace

std::vector<std::string> codeLoadedLines(std::string_view name, const CodeLoadedReply& r) {
    std::vector<std::string> out;
    wrapped(out, "", (name.empty() ? std::string() : std::string(name) + ": ") + r.summary + ".", kCodeLoadedColumns);
    const auto part = [&out](const char* heading, const std::vector<std::string>& lines) {
        bool any = false;
        for (const std::string& l : lines) any = any || !l.empty();
        if (!any) return;
        out.push_back(heading);
        for (const std::string& l : lines)
            if (!l.empty()) wrapped(out, "  ", l, kCodeLoadedColumns);
    };
    part("Keep BASIC from overwriting it:", {r.newCommand, r.newNote});
    part("Start it:", startLines(r));
    for (const std::string& w : r.warnings) wrapped(out, "", "Warning: " + w, kCodeLoadedColumns);
    return out;
}

Value CodeLoadedReply::toValue() const {
    return Value::object({{"summary", summary},
                          {"range", range},
                          {"area", area},
                          {"bank", bank},
                          {"newCommand", newCommand},
                          {"newNote", newNote},
                          {"callCommand", callCommand},
                          {"callNote", callNote},
                          {"usage", strings(usage)},
                          {"warnings", strings(warnings)},
                          {"started", started}});
}

} // namespace calcu::opening
