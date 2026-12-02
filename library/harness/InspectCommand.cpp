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

std::string text(const sessions::Value* v) { return v && v->string() ? *v->string() : std::string(); }

Reply inspectCmd(CommandContext& c) {
    const std::vector<std::string> w = words(c.line.argText);
    if (w.size() > 1) return refusedReply("usage: inspect [<view>]");
    if (w.empty()) {
        const sessions::ReplyMessage r = c.host.ask(sessions::Request{dbg::kInspectorMenuRequest, {}});
        if (!r.done) return refusedReply(r.reason);
        const sessions::Value v = r.result ? r.result->toValue() : sessions::Value();
        const sessions::Value* entries = v.find("entries");
        if (!entries || !entries->elements() || entries->elements()->empty()) return refusedReply(dbg::kNoInspector);
        // One line per view: its name, where the panel has it (a pill, or
        // Memory ▸ / Dump ▸ and the entry), and whether it applies now.
        std::vector<std::string> lines;
        for (const sessions::Value& e : *entries->elements()) {
            const std::string group = text(e.find("group"));
            const std::string where = group == "memory" ? "Memory ▸ " : group == "dump" ? "Dump ▸ " : "";
            const sessions::Value* on = e.find("enabled");
            lines.push_back(text(e.find("name")) + ": " + where + text(e.find("title")) +
                            (on && on->boolean() && !*on->boolean() ? " (not now)" : ""));
        }
        return doneReply(fromSession(*entries), std::move(lines));
    }
    const sessions::ReplyMessage r =
        c.host.ask(sessions::Request{dbg::kInspectorViewRequest, sessions::Value::object({{"view", w[0]}})});
    if (!r.done) return refusedReply(r.reason);
    const sessions::Value v = r.result ? r.result->toValue() : sessions::Value();
    std::vector<std::string> lines;
    Value arr = Value::array();
    if (const sessions::Value* ls = v.find("lines"); ls && ls->elements())
        for (const sessions::Value& l : *ls->elements()) {
            lines.push_back(text(&l));
            arr.push(lines.back());
        }
    return doneReply(std::move(arr), std::move(lines));
}

} // namespace

void addInspectCommand(CommandRegistry& r) {
    r.add("inspect", inspectCmd, "inspect [<view>]         an INSPECTOR view as text; without one, the views");
}

} // namespace calcu::harness
