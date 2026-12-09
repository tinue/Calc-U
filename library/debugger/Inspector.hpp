#pragma once
#include "machine/Capability.hpp"
#include "sessions/Messages.hpp"
#include "sessions/Payload.hpp"
#include <optional>
#include <string>
#include <vector>

// The INSPECTOR's views: a machine's state as text (pointers, memory
// tables, dumps), built by the product from its machine and shown by the
// library's INSPECTOR panel (qt6/InspectorPanel, the Web's ShellInspector)
// and the harness's `inspect`. The panel's frame is the library's; the
// views are the product's, so the panel asks this kind for its menu and
// its texts through the session requests `inspector-menu` and
// `inspector-view` (DebuggerPart). Owner: the machine (its main CPU).

namespace calcu::debugger {

// Where a view sits on the INSPECTOR's button bar: a pill of its own (as
// Pointers), or an entry of the Memory ▾ or the Dump ▾ pill menu.
enum class InspectorGroup { Pill, Memory, Dump };

const char* inspectorGroupName(InspectorGroup);   // "pill", "memory", "dump"

// The session's requests (DebuggerPart), the panel's and the harness's one
// way to the views: `inspector-menu` gives {entries: [{name, title, group,
// enabled}]}, empty for a machine without this kind; `inspector-view {view}`
// gives {view, lines}, refused with kNoInspector for such a machine and
// with the view names for a name it does not know.
inline const sessions::RequestName kInspectorMenuRequest{"inspector-menu"};
inline const sessions::RequestName kInspectorViewRequest{"inspector-view"};   // {view}
inline constexpr const char* kNoInspector = "The machine has no INSPECTOR.";

// Text the session puts into the INSPECTOR's output of its own accord (what
// a machine-code load says about keeping and starting the code): the stream
// topic `inspector-text`, History::None, one entry each; the panels add it
// to their output as a view's text, after emptying the output where
// `clear` (a preset built a new machine).
inline const sessions::TopicName kInspectorTextTopic{"inspector-text"};
struct InspectorText final : sessions::PayloadOf<InspectorText> {
    static constexpr sessions::PayloadKind kKind{"inspector-text"};
    std::vector<std::string> lines;
    bool clear = false;
    bool same(const InspectorText& o) const { return lines == o.lines && clear == o.clear; }
    sessions::Value toValue() const override;
};

struct InspectorEntry {
    std::string name;    // the short name: `inspect <name>`, `inspector-view {view}` ("pointers", "dump-disk-s2")
    std::string title;   // the pill's or the menu entry's text
    InspectorGroup group = InspectorGroup::Memory;
    bool enabled = true;   // false: the view does not apply right now (no RAM disk, no module there)
};

// The requests' replies read back, for the panels and `inspect`: the
// entries of an `inspector-menu` reply (a group it does not name is
// Memory, a missing `enabled` true), the lines of an `inspector-view` reply.
std::vector<InspectorEntry> inspectorEntries(const sessions::Value& menuReply);
std::vector<std::string> inspectorLines(const sessions::Value& viewReply);

class InspectorViews : public machine::Capability {
public:
    static constexpr machine::KindId kKind{"inspector"};
    machine::KindId kind() const override { return kKind; }

    // The machine's views in bar order. A view the model never has is left
    // out; one that does not apply right now is there, not enabled.
    virtual std::vector<InspectorEntry> menu() const = 0;
    // A view's lines, read without side effects; none for a name the
    // machine does not know.
    virtual std::optional<std::vector<std::string>> view(const std::string& name) const = 0;
};

} // namespace calcu::debugger
