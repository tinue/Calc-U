#pragma once
#include "harness/Reply.hpp"
#include "sessions/Value.hpp"

// A harness result as a session value, for a host that hands it on in its
// own JSON (the DAP's display-text): the value its JSON text reads as, a
// Decimal with places as the real number it writes.

namespace calcu::harness {

calcu::sessions::Value toSessionValue(const Value& value);

} // namespace calcu::harness
