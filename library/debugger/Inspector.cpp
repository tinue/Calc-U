#include "debugger/Inspector.hpp"

namespace calcu::debugger {

const char* inspectorGroupName(InspectorGroup g) {
    switch (g) {
        case InspectorGroup::Pill: return "pill";
        case InspectorGroup::Memory: return "memory";
        case InspectorGroup::Dump: return "dump";
    }
    return "memory";
}

} // namespace calcu::debugger
