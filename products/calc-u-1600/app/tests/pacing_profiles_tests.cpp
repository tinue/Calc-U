// The Sharp pacing profiles.
// The pacer itself is tested in library/pacing/tests/pacer_tests.cpp.

#include <cstdio>

#include "app/PacingProfiles.hpp"
#include "TestHarness.hpp"

namespace {

// The PC-1500, PC-1500A and PC-1600 each have a profile of 2 ms slices,
// with no jitter.
TEST(pacing_profiles_sharp) {
    for (calcu::machine::ModelId m : {calcu::machine::ModelId{"PC-1500"}, calcu::machine::ModelId{"PC-1500A"}, calcu::machine::ModelId{"PC-1600"}}) {
        const calcu::pacing::PacingProfile p = cu1600::pacingProfile(m);
        CHECK_EQ(p.slice.count(), 2'000);
        CHECK(!p.jitter);
    }
}

} // namespace
