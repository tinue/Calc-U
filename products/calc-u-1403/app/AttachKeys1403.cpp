#include "AttachKeys1403.hpp"

#include <string>
#include <vector>

#include "Machine/Catalogue1403.hpp"

namespace c1403 {

using calcu::debugger::attach::Key;
using calcu::debugger::attach::Kind;
using calcu::debugger::attach::Table;
using calcu::debugger::attach::Tables;

namespace {

// Every model of the product, the harness's PC-1421 too: a host that
// cannot run one refuses it when the set-up builds it.
const std::vector<const char*>& modelChoices() {
    static const std::vector<std::string> names = [] {
        std::vector<std::string> out;
        for (const calcu::machine::MachineDescriptor& m : harnessCatalogue().models()) out.push_back(m.model.value);
        return out;
    }();
    static const std::vector<const char*> choices = [] {
        std::vector<const char*> out;
        for (const std::string& n : names) out.push_back(n.c_str());
        return out;
    }();
    return choices;
}

Tables makeTables() {
    const std::vector<const char*> cpus{"sc61860"};
    const Key bank{"bank", Kind::Number, 0x0B, {}, "bank ", 0x08, true};
    Tables t;
    t.block = {
        {"model", Kind::Choice, 0, modelChoices()},
        {"reset", Kind::Choice, 0, {"none", "reset", "allReset"}},
        {"stopOnEntry", Kind::Bool},
        {"command", Kind::Text},
        {"program", Kind::Map},
        {"listings", Kind::FileList},
        {"symbols", Kind::FileList},
        {"boot", Kind::Choice, 0, {"debug"}},
        {"romSources", Kind::Folders},
    };
    t.program = {
        {"bin", Kind::Path},
        {"listing", Kind::Path},
        {"source", Kind::Path},
        {"symbols", Kind::PathList},
        {"cpu", Kind::Choice, 0, cpus},
        {"address", Kind::Number, 0xFFFF},
        {"entry", Kind::Text},
        {"after", Kind::Choice, 0, {"stopOnEntry", "call", "none"}},
        {"cleanStart", Kind::Bool},
    };
    t.listing = {{"path", Kind::Path}, {"source", Kind::Path}, {"cpu", Kind::Choice, 0, cpus}, bank};
    t.symbol = {{"path", Kind::Path}, {"cpu", Kind::Choice, 0, cpus}, bank};
    return t;
}

} // namespace

const Tables& attachKeys1403() {
    static const Tables kTables = makeTables();
    return kTables;
}

} // namespace c1403
