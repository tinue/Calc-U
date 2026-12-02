#pragma once
#include <functional>

#include "harness/Commands.hpp"

// Calc-U-1600's product commands under `c1600` (docs/formats/harness.md):
// `list-basic`, `cassette record|status`,
// `serial <port> feed|capture|link|report`, `call` (the loaders, the host
// drive and `inspect` are the library's commands). Every handler reaches the machine
// through the product's machine kinds and the generic kinds, or through the
// session's commands; none names a machine class.

namespace cu1600 {

class SharpAppPart;
class SerialScriptsPart;

// The parts of the run the commands work on; each nullptr when the session
// is not the harness's own run (harness attach to a frontend): the commands
// that need it are refused then.
struct SharpHarnessParts {
    std::function<SharpAppPart*()> app;
    std::function<SerialScriptsPart*()> serial;
};

void addSharpHarnessCommands(calcu::harness::CommandRegistry&, SharpHarnessParts);

} // namespace cu1600
