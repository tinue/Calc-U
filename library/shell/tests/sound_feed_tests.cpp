// The sink side of the sound: SoundFeed opens an AudioSink on SoundStart.
#include "TestHarness.hpp"
#include "shell/SoundFeed.hpp"
#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

using namespace calcu::shell;

namespace {

struct FakeSink : AudioSink {
    bool open = false;
    int starts = 0;
    int rate = 0;
    std::chrono::milliseconds opens{0};   // how long a start takes
    calcu::pacing::WallTime now{0};
    std::size_t roomLeft = 100000;
    std::vector<std::int16_t> written;
    bool start(int r, int) override {
        open = true;
        rate = r;
        ++starts;
        now += opens;
        return true;
    }
    void stop() override { open = false; }
    std::size_t room() const override { return roomLeft; }
    void write(const std::int16_t* s, std::size_t n) override {
        written.insert(written.end(), s, s + n);
        roomLeft -= std::min(roomLeft, n);
    }
    bool ranDry() const override { return false; }
};

// The session decides what is heard; the sink side
// opens on SoundStart at its rate, plays what it is given, keeps what the
// device has no room for up to a cap, and closes on SoundStop.
TEST(test_sound_feed) {
    using namespace calcu::sessions;
    FakeSink sink;
    std::vector<std::string> warnings;
    SoundFeed feed(sink, [&](const std::string& w) { warnings.push_back(w); }, [&] { return sink.now; });
    const std::vector<std::int16_t> tone(800, 5000);

    feed.deliver(SoundSamples{tone});
    CHECK(!sink.open);   // nothing before SoundStart
    feed.deliver(SoundStart{48000});
    CHECK(sink.open && sink.starts == 1 && sink.rate == 48000);
    feed.deliver(SoundSamples{tone});
    CHECK(sink.written.size() == tone.size());

    // No room: the backlog is trimmed once it passes 50 ms.
    sink.roomLeft = 0;
    for (int i = 0; i < 4; ++i) feed.deliver(SoundSamples{tone});
    CHECK(!warnings.empty());

    feed.deliver(SoundStop{});
    CHECK(!sink.open);
    feed.reopen();
    CHECK(!sink.open);   // nothing plays: the new device waits for sound
}

// A device that takes 430 ms to open: two 200 ms tones with a 200 ms pause,
// all made meanwhile or soon after, play whole and in their rhythm, late; the
// silence after them is shortened until the sound is on time again.
TEST(test_sound_feed_slow_device) {
    using namespace calcu::sessions;
    constexpr std::size_t kMs = 48;
    FakeSink sink;
    sink.opens = std::chrono::milliseconds(430);
    std::vector<std::string> warnings;
    SoundFeed feed(sink, [&](const std::string& w) { warnings.push_back(w); }, [&] { return sink.now; });

    std::vector<std::int16_t> made(40 * kMs, 0);   // the priming
    for (const std::int16_t level : {5000, 0, 6000}) made.insert(made.end(), 200 * kMs, level);
    const std::size_t sound = made.size();
    made.insert(made.end(), 2000 * kMs, 0);

    sink.roomLeft = 100 * kMs;
    feed.deliver(SoundStart{48000});
    std::size_t at = 0;
    const auto give = [&](std::size_t n) {
        n = std::min(n, made.size() - at);
        feed.deliver(SoundSamples{{made.begin() + static_cast<std::ptrdiff_t>(at), made.begin() + static_cast<std::ptrdiff_t>(at + n)}});
        at += n;
    };
    while (at < 470 * kMs) give(16 * kMs);   // what queued up while the sink opened
    while (at < made.size()) {               // then in step with the device
        sink.roomLeft += 16 * kMs;
        give(16 * kMs);
    }
    CHECK(warnings.empty());
    CHECK(sink.written.size() > sound);
    CHECK(std::equal(made.begin(), made.begin() + static_cast<std::ptrdiff_t>(sound), sink.written.begin()));
    const std::size_t shortened = made.size() - sink.written.size();
    CHECK(shortened >= 300 * kMs && shortened <= 470 * kMs);

    // Another default device: the sink opens again.
    feed.reopen();
    CHECK(sink.open);
    CHECK_EQ(sink.starts, 2);
}

} // namespace
