#pragma once
// Host values in a preset's text: `{{ year }}`, `{{ month }}`, `{{ day }}`,
// `{{ hour }}`, `{{ minute }}`, `{{ second }}`, each optionally with a width
// padded with zeros (`{{ minute:02 }}` gives 05). A value is the host's local
// date and time when the step runs (SessionContext::hostTime), as plain
// digits; a layout is built from the parts, so that a program reading it
// always gets the same one, whatever the host's own date format.
#include <optional>
#include <string>
#include <string_view>

#include "peripherals/RealTimeClock.hpp"

namespace calcu::presets {

// The first mistake among the placeholders of `text`, as a sentence; none:
// every `{{` opens a known placeholder that closes.
std::optional<std::string> hostValuesError(std::string_view text);
// `text` without its placeholders: what is typed besides their digits.
std::string withoutHostValues(std::string_view text);
// `text` with each placeholder replaced by its value at `t`; a text with a
// mistake (hostValuesError) is returned as it is.
std::string fillHostValues(std::string_view text, const peripherals::HostDateTime& t);

} // namespace calcu::presets
