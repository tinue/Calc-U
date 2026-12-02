// `inspect [<view>]`: an INSPECTOR view as text, the session request
// `inspector-view` the panel sends too, so the harness reads what the
// panel shows; without a view, the machine's views from `inspector-menu`.
// Every product has the command; a machine without views refuses it.
#include "debugger/Inspector.hpp"
#include "harness/Commands.hpp"
#include "harness/HarnessHost.hpp"

namespace calcu::harness {

namespace {

namespace dbg = calcu::debugger;

Reply inspectCmd(CommandContext& c) {
    const std::vector<std::string> w = words(c.line.argText);
    if (w.size() > 1) return refusedReply("usage: inspect [<view>]");
    if (w.empty()) {
        const sessions::ReplyMessage r = c.host.ask(sessions::Request{dbg::kInspectorMenuRequest, {}});
        if (!r.done) return refusedReply(r.reason);
        const sessions::Value v = r.result ? r.result->toValue() : sessions::Value();
        const std::vector<dbg::InspectorEntry> entries = dbg::inspectorEntries(v);
        if (entries.empty()) return refusedReply(dbg::kNoInspector);
        // One line per view: its name, where the panel has it (a pill, or
        // Memory ▸ / Dump ▸ and the entry), and whether it applies now.
        std::vector<std::string> lines;
        for (const dbg::InspectorEntry& e : entries) {
            const char* where = e.group == dbg::InspectorGroup::Memory ? "Memory ▸ "
                                : e.group == dbg::InspectorGroup::Dump ? "Dump ▸ "
                                                                       : "";
            lines.push_back(e.name + ": " + where + e.title + (e.enabled ? "" : " (not now)"));
        }
        return doneReply(fromSession(*v.find("entries")), std::move(lines));
    }
    const sessions::ReplyMessage r =
        c.host.ask(sessions::Request{dbg::kInspectorViewRequest, sessions::Value::object({{"view", w[0]}})});
    if (!r.done) return refusedReply(r.reason);
    const sessions::Value v = r.result ? r.result->toValue() : sessions::Value();
    std::vector<std::string> lines = dbg::inspectorLines(v);
    Value arr = Value::array();
    for (const std::string& l : lines) arr.push(l);
    return doneReply(std::move(arr), std::move(lines));
}

} // namespace

void addInspectCommand(CommandRegistry& r) {
    r.add("inspect", inspectCmd, "inspect [<view>]         an INSPECTOR view as text; without one, the views");
}

} // namespace calcu::harness
