// The audio output's thread: a device that opens slowly does not hold up the
// GUI thread, which runs the session. On a sink of the test's; no device is
// opened.
#include "TestHarness.hpp"
#include "qt6/AudioOutput.hpp"
#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

using namespace calcu;
using namespace std::chrono_literals;

namespace {

struct Seen {
    std::atomic<bool> opened{false}, stopped{false};
    std::atomic<std::size_t> samples{0};
    std::thread::id opener, closer;
};

struct SlowSink final : shell::AudioSink {
    Seen& seen;
    explicit SlowSink(Seen& s) : seen(s) {}
    bool start(int, int) override {
        std::this_thread::sleep_for(400ms);
        seen.opener = std::this_thread::get_id();
        seen.opened = true;
        return true;
    }
    void stop() override {
        seen.closer = std::this_thread::get_id();
        seen.stopped = true;
    }
    std::size_t room() const override { return 100000; }
    void write(const std::int16_t*, std::size_t n) override { seen.samples += n; }
    bool ranDry() const override { return false; }
};

} // namespace

TEST(audio_output_opens_without_holding_up_the_gui_thread) {
    Seen seen;
    {
        qt6::AudioOutput out(std::make_unique<SlowSink>(seen), nullptr);
        const auto t0 = std::chrono::steady_clock::now();
        out.deliver(sessions::SoundStart{48000});
        out.deliver(sessions::SoundSamples{std::vector<std::int16_t>(800, 5000)});
        CHECK(std::chrono::steady_clock::now() - t0 < 200ms);
        CHECK(!seen.opened);
        for (int i = 0; i < 500 && seen.samples == 0; ++i) std::this_thread::sleep_for(10ms);
        CHECK_EQ(seen.samples.load(), std::size_t{800});   // what came meanwhile is played
    }
    // Its end closes the device, on the thread that opened it.
    CHECK(seen.stopped);
    CHECK(seen.opener == seen.closer);
    CHECK(seen.opener != std::this_thread::get_id());
}
