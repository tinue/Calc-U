#include "ControlRules1403.hpp"

#include "Machine/Catalogue1403.hpp"
#include "media/HostDriveFolder.hpp"

namespace c1403 {

std::optional<std::string> ControlRules1403::unavailable(const calcu::control::EntryKey& key,
                                                         const calcu::machine::Machine& m) const {
    const auto* insert = std::get_if<calcu::control::InsertKey>(&key);
    if (!insert || insert->id.value != kFloppyY) return std::nullopt;
    for (const auto& e : m.plugged().byPlace)
        if (e.peripheral.value == calcu::media::kHostDrive) return std::string(kYIsTheHostDrive);
    return std::nullopt;
}

} // namespace c1403
