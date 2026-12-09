#include "debugger/Inspector.hpp"

#include "sessions/Args.hpp"

namespace calcu::debugger {

const char* inspectorGroupName(InspectorGroup g) {
    switch (g) {
        case InspectorGroup::Pill: return "pill";
        case InspectorGroup::Memory: return "memory";
        case InspectorGroup::Dump: return "dump";
    }
    return "memory";
}

std::vector<InspectorEntry> inspectorEntries(const sessions::Value& menuReply) {
    std::vector<InspectorEntry> out;
    const sessions::Value* entries = menuReply.find("entries");
    if (!entries || !entries->elements()) return out;
    for (const sessions::Value& e : *entries->elements()) {
        const std::string group = sessions::textArg(e, "group");
        const sessions::Value* on = e.find("enabled");
        out.push_back({sessions::textArg(e, "name"), sessions::textArg(e, "title"),
                       group == "pill"   ? InspectorGroup::Pill
                       : group == "dump" ? InspectorGroup::Dump
                                         : InspectorGroup::Memory,
                       !on || !on->boolean() || *on->boolean()});
    }
    return out;
}

sessions::Value InspectorText::toValue() const {
    sessions::Value::Array a;
    for (const std::string& l : lines) a.push_back(sessions::Value(l));
    return sessions::Value::object({{"lines", sessions::Value(std::move(a))}, {"clear", sessions::Value(clear)}});
}

std::vector<std::string> inspectorLines(const sessions::Value& viewReply) {
    std::vector<std::string> out;
    if (const sessions::Value* lines = viewReply.find("lines"); lines && lines->elements())
        for (const sessions::Value& l : *lines->elements()) out.push_back(l.string() ? *l.string() : std::string());
    return out;
}

} // namespace calcu::debugger
