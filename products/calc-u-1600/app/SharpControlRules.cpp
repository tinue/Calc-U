#include "app/SharpControlRules.hpp"

#include <variant>

#include "Machine/SharpCatalogue.hpp"
#include "Machine/SharpProductKinds.hpp"
#include "machine/Capability.hpp"
#include "sessions/Payload.hpp"
#include "sessions/Value.hpp"

namespace cu1600 {

namespace {

using calcu::machine::Machine;
namespace sessions = calcu::sessions;

std::string pluggedAt(const Machine& m, const char* place) {
    for (const auto& e : m.plugged().byPlace)
        if (e.place.steps.size() == 1 && e.place.steps[0].value == place) return e.peripheral.value;
    return {};
}

calcu::control::ProductEntry entry(const char* name, sessions::Value v) {
    return calcu::control::ProductEntry{name, sessions::valuePayload(name, std::move(v))};
}

} // namespace

void SharpControlRules::productEntries(const Machine& m, const calcu::control::ControlState&,
                                       std::vector<calcu::control::ProductEntry>& out) const {
    const bool pc1600 = m.model().value == sharp::kPC1600;
    const std::string printer = pluggedAt(m, sharp::kPrinter);
    const bool ce1600p = printer == sharp::kCE1600P;
    out.push_back(entry(kCe158PrinterPanelEntry,
                        sessions::Value::object({{"shown", pluggedAt(m, sharp::kInterface) == sharp::kCE158}})));
    const bool modules = calcu::machine::first<sharp::ModuleImages>(m) != nullptr;
    out.push_back(entry(kModuleYamlEntry, sessions::Value::object({{"enabled", modules},
                                                                   {"reason", std::string(modules ? "" : kNoModules)}})));
    if (pc1600 && !ce1600p)
        out.push_back(entry(kCe1600pNextVariantEntry,
                            sessions::Value::object({{"variant", m_in.ce1600pNextVariant ? m_in.ce1600pNextVariant()
                                                                                          : std::string("New")}})));
}

} // namespace cu1600
