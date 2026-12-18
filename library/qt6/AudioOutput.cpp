#include "qt6/AudioOutput.hpp"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QDebug>
#include <QIODevice>
#include <algorithm>
#include <variant>

#include "pacing/WallClock.hpp"
#include "qt6/SessionHost.hpp"

namespace calcu::qt6 {

namespace {
constexpr int kBytesPerSample = 2;
} // namespace

// The sink on a device of the host; all of it on the audio thread.
class AudioOutput::DeviceSink final : public shell::AudioSink {
public:
    // The device of the next start. The GUI thread looks it up (QMediaDevices
    // belongs to it) and hands it over.
    void setDevice(const QAudioDevice& d) { m_device = d; }

    bool start(int sampleRate, int bufferMs) override {
        if (m_device.isNull()) {
            if (!m_warned) qWarning() << "AudioOutput: no default audio output; buzzer is silent";
            m_warned = true;
            return false;
        }
        QAudioFormat format;
        format.setSampleRate(sampleRate);
        format.setChannelCount(1);
        format.setSampleFormat(QAudioFormat::Int16);

        m_sink = std::make_unique<QAudioSink>(m_device, format);
        m_sink->setBufferSize(sampleRate * kBytesPerSample * bufferMs / 1000);
        m_io = m_sink->start();
        if (!m_io || m_sink->error() != QAudio::NoError) {
            if (!m_warned) {
                qWarning() << "AudioOutput: could not open" << m_device.description() << "- error" << m_sink->error()
                           << "; buzzer is silent";
            }
            m_warned = true;
            stop();
            return false;
        }
        return true;
    }
    void stop() override {
        m_io = nullptr;
        if (m_sink) m_sink->stop();
        m_sink.reset();
    }
    std::size_t room() const override {
        return m_sink ? static_cast<std::size_t>(std::max<qsizetype>(m_sink->bytesFree(), 0)) / kBytesPerSample : 0;
    }
    void write(const std::int16_t* samples, std::size_t count) override {
        if (m_io) m_io->write(reinterpret_cast<const char*>(samples), static_cast<qint64>(count) * kBytesPerSample);
    }
    bool ranDry() const override { return m_sink && m_sink->state() == QAudio::IdleState; }

private:
    QAudioDevice m_device;
    std::unique_ptr<QAudioSink> m_sink;
    QIODevice* m_io = nullptr;   // m_sink's push device while playing
    bool m_warned = false;       // no device / open failure logged once
};

AudioOutput::AudioOutput(std::unique_ptr<shell::AudioSink> sink, QObject* parent)
    : QObject(parent),
      m_sink(std::move(sink)),
      m_feed(std::make_unique<shell::SoundFeed>(
          *m_sink, [](const std::string& text) { qDebug().noquote() << QString::fromStdString(text); },
          pacing::steadyWallTime)),
      m_worker(std::make_unique<QObject>()) {
    m_worker->moveToThread(&m_thread);
    // On the audio thread, as its last act: the device closes where it was opened.
    connect(&m_thread, &QThread::finished, m_worker.get(), [this] {
        m_feed.reset();
        m_sink.reset();
    }, Qt::DirectConnection);
    m_thread.setObjectName(QStringLiteral("audio output"));
    m_thread.start();
}

AudioOutput::AudioOutput(SessionHost& host, QObject* parent) : AudioOutput(std::make_unique<DeviceSink>(), parent) {
    m_deviceSink = static_cast<DeviceSink*>(m_sink.get());
    m_devices = std::make_unique<QMediaDevices>();
    connect(m_devices.get(), &QMediaDevices::audioOutputsChanged, this, &AudioOutput::followDefaultDevice);
    followDefaultDevice();
    host.addMessageHandler([this](const sessions::Message& m) { deliver(m); });
}

AudioOutput::~AudioOutput() {
    m_thread.quit();
    m_thread.wait();
}

void AudioOutput::onAudioThread(std::function<void()> job) {
    QMetaObject::invokeMethod(m_worker.get(), std::move(job), Qt::QueuedConnection);
}

void AudioOutput::deliver(const sessions::Message& m) {
    if (std::holds_alternative<sessions::SoundStart>(m) || std::holds_alternative<sessions::SoundSamples>(m) ||
        std::holds_alternative<sessions::SoundStop>(m))
        onAudioThread([this, m] { m_feed->deliver(m); });
}

// Another default output (headphones plugged in): sound that plays moves there.
void AudioOutput::followDefaultDevice() {
    const QAudioDevice device = QMediaDevices::defaultAudioOutput();
    if (device.id() == m_deviceId) return;
    m_deviceId = device.id();
    onAudioThread([this, device] {
        m_deviceSink->setDevice(device);
        m_feed->reopen();
    });
}

} // namespace calcu::qt6
