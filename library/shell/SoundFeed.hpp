#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "pacing/WallClock.hpp"
#include "sessions/Messages.hpp"

namespace calcu::shell {

// The host's audio output, push mode, mono int16 at the rate the session's
// SoundStart names (Qt: qt6::AudioOutput, a QAudioSink).
class AudioSink {
public:
    virtual ~AudioSink() = default;
    // Opens the default output with a buffer of `bufferMs`; false if there
    // is none or it can't be opened (the sink reports why, once).
    virtual bool start(int sampleRate, int bufferMs) = 0;
    virtual void stop() = 0;
    // Samples the sink can take right now.
    virtual std::size_t room() const = 0;
    virtual void write(const std::int16_t* samples, std::size_t count) = 0;
    // True when the sink played out everything it had (an audible gap).
    virtual bool ranDry() const = 0;
};

// ── SoundFeed: the session's sound messages into an AudioSink ───────────
//
// What is heard is the app session's decision: it sends SoundStart on the first sound after silence (then
// 40 ms of priming silence), SoundSamples at regular speed only, and
// SoundStop after 30 seconds of silence. The sink side keeps the carry-over:
// samples the sink had no room for wait for the next message, up to a
// small cap, so latency can't build up (the sink's room() cannot be read
// across a thread boundary, so this stays on the frontend's side).
//
// A device that opens slowly cuts nothing off: what the machine made
// meanwhile is played late, the cap wider by the time the opening took. The
// next long silence is shortened until the sound is on time again; pauses up
// to kKeptPauseMs, such as BEEP's between its tones, keep their length.
// All calls on one thread, the sink's.
class SoundFeed {
public:
    // `gap`: each audible gap or cut, said for the app log's debug level (a
    // busy host makes many).
    using Gap = std::function<void(const std::string&)>;
    // `clock` measures how long the sink takes to open.
    SoundFeed(AudioSink& sink, Gap gap, pacing::WallClock clock);
    ~SoundFeed();

    // A SoundStart, SoundSamples or SoundStop; other messages are ignored.
    void deliver(const calcu::sessions::Message& message);
    // The sink's device is another one now: an open sink closes and opens again.
    void reopen();
    bool open() const { return m_open; }

    static constexpr int kSinkBufferMs = 100;
    static constexpr int kKeptPauseMs = 300;

private:
    void feed(const std::int16_t* samples, std::size_t n);
    void startSink(int rate);
    void stopSink();
    std::size_t samplesIn(int ms) const { return static_cast<std::size_t>(m_rate) * static_cast<std::size_t>(ms) / 1000; }

    AudioSink& m_sink;
    Gap m_gap;
    bool m_open = false;
    bool m_justStarted = false;
    int m_rate = 0;
    pacing::WallClock m_clock;
    std::size_t m_late = 0;    // samples made while the sink opened, until caught up
    std::size_t m_quiet = 0;   // samples of silence since the last sound
    std::vector<std::int16_t> m_pending;   // given but not yet accepted by the sink
};

} // namespace calcu::shell
