#include "machine/PiezoSampler.hpp"

#include <algorithm>
#include <cmath>

namespace calcu::machine {

namespace {
// DC-blocker corner. Well under the buzzers' lowest audible tones, high
// enough that a parked line settles within a fraction of a second.
constexpr double kHighPassHz = 20.0;
constexpr double kPi = 3.14159265358979323846;
} // namespace

PiezoSampler::PiezoSampler(double cpuHz, Transducer transducer, int sampleRate)
    : m_cyclesPerSample(cpuHz / sampleRate),
      m_sampleRate(sampleRate),
      m_hpCoeff(1.0 - 2.0 * kPi * kHighPassHz / sampleRate),
      m_ring(static_cast<std::size_t>(sampleRate)) {
    setTransducer(transducer);
}

void PiezoSampler::setTransducer(Transducer transducer) {
    m_stageCount = 0;
    m_gain = transducer.gain;
    for (const TransducerStage& spec : transducer.stages) {
        if (m_stageCount == kMaxStages) break;
        // RBJ Audio EQ Cookbook high-/low-pass and peaking EQ, normalized by a0.
        const double w = 2.0 * kPi * spec.hz / m_sampleRate;
        const double alpha = std::sin(w) / (2.0 * spec.q);
        const double c = std::cos(w);
        Biquad& bq = m_stages[m_stageCount++];
        bq = Biquad{};
        double b0, b1, b2, a0, a1, a2;
        if (spec.kind == TransducerStage::Kind::Peak) {
            const double amp = std::pow(10.0, spec.gainDb / 40.0);
            b0 = 1.0 + alpha * amp;
            b1 = -2.0 * c;
            b2 = 1.0 - alpha * amp;
            a0 = 1.0 + alpha / amp;
            a1 = -2.0 * c;
            a2 = 1.0 - alpha / amp;
        } else {
            const bool highPass = spec.kind == TransducerStage::Kind::HighPass;
            const double edge = highPass ? (1.0 + c) / 2.0 : (1.0 - c) / 2.0;
            b0 = edge;
            b1 = highPass ? -2.0 * edge : 2.0 * edge;
            b2 = edge;
            a0 = 1.0 + alpha;
            a1 = -2.0 * c;
            a2 = 1.0 - alpha;
        }
        bq.b0 = b0 / a0;
        bq.b1 = b1 / a0;
        bq.b2 = b2 / a0;
        bq.a1 = a1 / a0;
        bq.a2 = a2 / a0;
    }
}

void PiezoSampler::emitSample() {
    const double x = m_area / m_cyclesPerSample;   // 0..1 duty over the interval
    m_phase = 0.0;
    m_area = 0.0;
    double y = x - m_hpPrevIn + m_hpCoeff * m_hpPrevOut;
    m_hpPrevIn = x;
    m_hpPrevOut = y;
    for (int i = 0; i < m_stageCount; ++i) y = m_stages[i].process(y);

    const double scaled = std::clamp(y * m_gain, -1.0, 1.0) * 32767.0;
    const auto s = static_cast<std::int16_t>(std::lround(scaled));
    const std::size_t cap = m_ring.size();
    if (m_count == cap) {   // full: drop the oldest
        m_head = (m_head + 1) % cap;
        --m_count;
    }
    m_ring[(m_head + m_count) % cap] = s;
    ++m_count;
}

std::size_t PiezoSampler::drain(std::int16_t* out, std::size_t max) {
    const std::size_t n = std::min(max, m_count);
    const std::size_t cap = m_ring.size();
    for (std::size_t i = 0; i < n; ++i) out[i] = m_ring[(m_head + i) % cap];
    m_head = (m_head + n) % cap;
    m_count -= n;
    return n;
}

} // namespace calcu::machine
