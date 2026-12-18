#pragma once
#include <QMediaDevices>
#include <QObject>
#include <QThread>
#include <functional>
#include <memory>

#include "shell/SoundFeed.hpp"

namespace calcu::qt6 {

class SessionHost;

// The host's default audio output, fed with a session's sound: a
// QAudioSink behind a shell::SoundFeed. The app session decides what is
// heard; this plays it. Construct it with the window as parent, so it
// outlives the session host (whose message handlers call it), and after
// the host offers sessions::HostService::AudioSink.
//
// Threads: opening an output device blocks, each time (0.03 to 0.45 s on
// macOS, by the device), and the session runs on the GUI thread. So the sink
// and its feed live on a thread of their own, which takes the sound messages
// in order: the machine runs on while the device opens, and the feed plays
// what it made meanwhile.
class AudioOutput : public QObject {
    Q_OBJECT
public:
    AudioOutput(SessionHost& host, QObject* parent);
    // On a sink of the caller's, without a host (tests). The sink is called
    // and destroyed on the audio thread.
    AudioOutput(std::unique_ptr<shell::AudioSink> sink, QObject* parent);
    ~AudioOutput() override;   // waits for the audio thread

    // The GUI thread: takes the sound's own messages, returns at once.
    void deliver(const sessions::Message& m);

private:
    class DeviceSink;
    void onAudioThread(std::function<void()> job);
    void followDefaultDevice();

    // The audio thread's, after the constructor.
    std::unique_ptr<shell::AudioSink> m_sink;
    std::unique_ptr<shell::SoundFeed> m_feed;

    DeviceSink* m_deviceSink = nullptr;   // m_sink, when it plays on the host's device
    std::unique_ptr<QMediaDevices> m_devices;
    QByteArray m_deviceId;                // the default output last told to m_deviceSink
    QThread m_thread;
    std::unique_ptr<QObject> m_worker;    // lives on m_thread: where its jobs run
};

} // namespace calcu::qt6
