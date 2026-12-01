// Host values in a preset's text: the placeholders filled with the host's
// date and time, the widths, the mistakes; and in `type:` the read
// checks and the digits typed at the session's host time.
#include "PresetRig.hpp"
#include "TestHarness.hpp"
#include "presets/HostValues.hpp"

using namespace calcu::presets;
using namespace calcu::presets::test;

namespace {
const calcu::peripherals::HostDateTime kAt{2026, 12, 1, 2, 9, 5, 7, 0};
}

TEST(host_values_filled_plain_and_padded) {
    CHECK_EQ(fillHostValues("{{ year }}", kAt), std::string("2026"));
    CHECK_EQ(fillHostValues("{{day:02}}.{{ month:02 }}.{{ year }}", kAt), std::string("01.12.2026"));
    CHECK_EQ(fillHostValues("T={{ hour }}:{{ minute:02 }}:{{ second:02 }}", kAt), std::string("T=9:05:07"));
    CHECK_EQ(fillHostValues("{{ year:02 }} {{ day:04 }}", kAt), std::string("2026 0001"));
    CHECK_EQ(fillHostValues("RUN", kAt), std::string("RUN"));
    CHECK_EQ(withoutHostValues("A={{ year }}:B={{ day:02 }}"), std::string("A=:B="));
}

TEST(host_values_mistakes_named) {
    CHECK(!hostValuesError("{{ year }} and }}"));
    CHECK_EQ(hostValuesError("{{ year").value_or(""), std::string("A {{ is not closed by }}."));
    CHECK_EQ(hostValuesError("{{ weekday }}").value_or(""),
             std::string("{{ weekday }} is no host value; there are year, month, day, hour, minute and second."));
    CHECK_EQ(hostValuesError("{{ Year }}").value_or(""),
             std::string("{{ Year }} is no host value; there are year, month, day, hour, minute and second."));
    for (const char* bad : {"{{ day:2 }}", "{{ day:00 }}", "{{ day:010 }}", "{{ day: }}", "{{ day:yy }}"})
        CHECK(hostValuesError(bad)->find("has no format of the form :0N") != std::string::npos);
}

TEST(type_host_values_checked_when_read) {
    Reading rd;
    CHECK(hasLine({rd.error(header() + "keys:\n  - type: {{ yeer }}\n")},
                  "line 4: type: {{ yeer }} is no host value"));
    CHECK(hasLine({rd.error(header() + "keys:\n  - type: 1{{ day\n")}, "line 4: type: A {{ is not closed by }}."));
    // test-seg types only 0-3, so no host value.
    CHECK(hasLine({rd.error(header() + "keys:\n  - type: {{ day }}\n")},
                  "line 4: No key types the digit 4 of a host value on the test-seg."));
}
