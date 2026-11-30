#include "opening/ProgramLoader.hpp"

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

std::string typedInReason(const TypedIn& r) {
    std::string reason = r.error;
    if (!r.rejectedLines.empty()) {
        reason += ":";
        for (std::size_t i = 0; i < r.rejectedLines.size(); ++i)
            reason += (i == 0 ? " \"" : ", \"") + r.rejectedLines[i] + "\"";
    }
    if (!reason.empty() && reason.back() != '.') reason += '.';
    if (!reason.empty()) reason[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(reason[0])));
    return reason;
}

std::string programRefusal(std::string_view name, const std::string& reason) {
    return name.empty() ? reason : std::string(name) + ": " + reason;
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

Value CodeLoadedReply::toValue() const {
    return Value::object({{"summary", summary},
                          {"range", range},
                          {"area", area},
                          {"bank", bank},
                          {"newCommand", newCommand},
                          {"newNote", newNote},
                          {"callCommand", callCommand},
                          {"callNote", callNote},
                          {"warnings", strings(warnings)},
                          {"started", started}});
}

} // namespace calcu::opening
