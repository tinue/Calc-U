#include "shell/Lamp.hpp"

namespace calcu::shell {

bool LampHold::lit(bool active, double nowMs) {
    if (active) offAt_ = nowMs + kLampHoldMs;
    return active || nowMs < offAt_;
}

} // namespace calcu::shell
