#include "app/SharpFileKinds.hpp"

namespace cu1600 {

using calcu::opening::Way;

std::vector<std::string> presetExtensions() { return {".pc1500", ".pc1500a", ".pc1600"}; }

std::map<Way, std::uint64_t> openLimits() {
    return {{Way::Drop, kMaxOpenBytes}, {Way::OpenWith, kMaxOpenBytes}, {Way::Start, kMaxOpenBytes}};
}

} // namespace cu1600
