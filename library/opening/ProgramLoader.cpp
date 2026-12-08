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

std::vector<std::string> codeLoadedLines(std::string_view name, const CodeLoadedReply& r) {
    std::vector<std::string> out{(name.empty() ? std::string() : std::string(name) + ": ") + r.summary + "."};
    const auto part = [&out](const char* heading, const std::vector<std::string>& lines) {
        bool any = false;
        for (const std::string& l : lines) any = any || !l.empty();
        if (!any) return;
        out.push_back(heading);
        for (const std::string& l : lines)
            if (!l.empty()) out.push_back("  " + l);
    };
    part("Keep BASIC from overwriting it:", {r.newCommand, r.newNote});
    part("Start it:", r.usage.empty() ? std::vector<std::string>{r.callCommand, r.callNote} : r.usage);
    for (const std::string& w : r.warnings) out.push_back("Warning: " + w);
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
