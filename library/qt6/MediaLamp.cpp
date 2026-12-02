#include "qt6/MediaLamp.hpp"

#include <algorithm>
#include <chrono>

#include "media/MediaTopics.hpp"
#include "qt6/SessionHost.hpp"

namespace calcu::qt6 {

namespace {
double nowMs() {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
} // namespace

MediaLamp::MediaLamp(SessionHost& host, std::string place, QObject* parent)
    : QObject(parent), host_(host), place_(std::move(place)) {
    off_.setSingleShot(true);
    connect(&off_, &QTimer::timeout, this, &MediaLamp::refresh);
    connect(&host_, &SessionHost::topicChanged, this, [this](const QString& topic) {
        if (topic == QLatin1String(media::kMediaActivityTopic.value.c_str())) refresh();
    });
    refresh();
}

void MediaLamp::refresh() {
    const auto* a = host_.topics().stateOf<media::MediaActivity>(media::kMediaActivityTopic);
    const bool active = a && std::find(a->active.begin(), a->active.end(), place_) != a->active.end();
    const double now = nowMs();
    const bool lit = hold_.lit(active, now);
    if (lit && !active) off_.start(std::max(1, static_cast<int>(hold_.offAt() - now) + 1));   // look again then
    if (lit == lit_) return;
    lit_ = lit;
    emit changed(lit_);
}

} // namespace calcu::qt6
