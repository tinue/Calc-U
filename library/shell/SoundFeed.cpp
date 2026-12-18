#include "shell/SoundFeed.hpp"

#include <algorithm>
#include <cstdlib>
#include <utility>
#include <variant>

namespace calcu::shell {

SoundFeed::SoundFeed(AudioSink& sink, Gap gap, pacing::WallClock clock)
    : m_sink(sink), m_gap(std::move(gap)), m_clock(std::move(clock)) {}

SoundFeed::~SoundFeed() { stopSink(); }

void SoundFeed::reopen() {
    if (!m_open) return;
    stopSink();
    startSink(m_rate);
}

void SoundFeed::startSink(int rate) {
    m_rate = rate;
    m_quiet = 0;
    const pacing::WallTime before = m_clock();
    m_open = rate > 0 && m_sink.start(rate, kSinkBufferMs);
    m_late = m_open ? static_cast<std::size_t>(pacing::ticksIn(m_clock() - before, static_cast<machine::TickRate>(rate))) : 0;
    m_justStarted = true;
}

void SoundFeed::deliver(const calcu::sessions::Message& message) {
    using namespace calcu::sessions;
    if (const auto* start = std::get_if<SoundStart>(&message)) {
        stopSink();
        startSink(start->sampleRate);
    } else if (const auto* s = std::get_if<SoundSamples>(&message)) {
        if (m_open) feed(s->mono.data(), s->mono.size());
    } else if (std::holds_alternative<SoundStop>(message)) {
        stopSink();
    }
}

void SoundFeed::feed(const std::int16_t* samples, std::size_t n) {
    // Audio the sink had no room for is carried to the next message (the
    // device consumes in hardware-period chunks). Once a stall pushes that
    // backlog past the cap, the oldest is dropped back down to the trim
    // level rather than just to the cap: production and consumption run at
    // the same rate, so a backlog drains only in a long silence.
    const std::size_t onTime = samplesIn(15);
    const std::size_t maxPending = m_late + samplesIn(50);
    const std::size_t trimPending = m_late + onTime;

    // The sink went idle = it played out everything it had (a sink started
    // just now is idle only because it has no data yet).
    if (!m_justStarted && m_sink.ranDry() && n > 0)
        m_gap("AudioOutput: sink ran dry (emulation behind audio clock) -- audible gap");
    m_justStarted = false;
    for (std::size_t i = 0; i < n; ++i) {
        m_quiet = std::abs(int{samples[i]}) <= sessions::kSilence ? m_quiet + 1 : 0;
        if (m_quiet > samplesIn(kKeptPauseMs)) {
            if (m_pending.size() > onTime) continue;   // late: this much less silence
            m_late = 0;
        }
        m_pending.push_back(samples[i]);
    }
    const std::size_t count = std::min(m_sink.room(), m_pending.size());
    if (count > 0) {
        m_sink.write(m_pending.data(), count);
        m_pending.erase(m_pending.begin(), m_pending.begin() + static_cast<std::ptrdiff_t>(count));
    }
    if (m_pending.size() > maxPending) {
        m_gap("AudioOutput: backlog " + std::to_string(m_pending.size() * 1000 / static_cast<std::size_t>(m_rate)) +
               " ms beyond the sink buffer -- audible cut");
        m_pending.erase(m_pending.begin(), m_pending.end() - static_cast<std::ptrdiff_t>(trimPending));
    }
}

void SoundFeed::stopSink() {
    if (!m_open) return;
    m_sink.stop();
    m_open = false;
    m_pending.clear();
}

} // namespace calcu::shell
