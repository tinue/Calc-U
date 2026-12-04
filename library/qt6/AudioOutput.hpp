#pragma once
#include <QObject>
#include <cstdint>
#include <memory>

#include "shell/SoundFeed.hpp"

class QAudioSink;
class QIODevice;

namespace calcu::qt6 {

class SessionHost;

// The host's default audio output, fed with a session's sound: a
// QAudioSink behind a shell::SoundFeed. The app session decides what is
// heard; this plays it. Construct it with the window as parent, so it
// outlives the session host (whose message handlers call it), and after
// the host offers sessions::HostService::AudioSink. The audio backend's
// first start (~0.5 s on macOS) is paid right after startup, at the
// machine's `sampleRate`, not at the first BEEP.
class AudioOutput : public QObject, private shell::AudioSink {
    Q_OBJECT
public:
    AudioOutput(SessionHost& host, int sampleRate, QObject* parent);
    ~AudioOutput() override;

private:
    // shell::AudioSink
    bool start(int sampleRate, int bufferMs) override;
    void stop() override;
    std::size_t room() const override;
    void write(const std::int16_t* samples, std::size_t count) override;
    bool ranDry() const override;

    std::unique_ptr<shell::SoundFeed> m_feed;
    QAudioSink* m_sink = nullptr;
    QIODevice* m_io = nullptr;   // m_sink's push device while playing
    bool m_warned = false;       // no device / open failure logged once
};

} // namespace calcu::qt6
