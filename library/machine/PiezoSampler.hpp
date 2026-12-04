#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// ── A buzzer's drive line -> PCM ─────────────────────────────────────────
//
// A machine's buzzer is one output line: the ROM bit-bangs it (PC-1500,
// PC-1600) or the CPU's tone generator drives it (SC61860). Nothing here
// knows how: the owner reports every change of the line with setLevel()
// and credits elapsed CPU time with advance(); this turns the 1-bit
// waveform into mono 16-bit PCM at a fixed host sample rate. Pitch and
// duration come entirely from the emulated machine's own cycle timing.
//
// Each output sample is the box-filtered average of the line over its
// sample interval (edges land between sample boundaries -- averaging keeps
// the duty cycle exact and suppresses the worst aliasing), followed by a
// one-pole DC-blocking high-pass: a real piezo is AC-coupled, so a line
// parked high or low decays to silence without a click.
//
// Optionally a Transducer follows: a biquad cascade modelling how one
// machine's piezo disc actually sounds, fitted to recordings of that
// machine (so the fits belong to its product). The drive signal stays the
// machine's square wave; this only shapes it the way the buzzer's acoustic
// response does.
//
// Not thread-safe on its own: the owning machine serializes access.

namespace calcu::machine {

// One RBJ (Audio EQ Cookbook) biquad of a transducer model.
struct TransducerStage {
    enum class Kind { HighPass, LowPass, Peak };
    Kind kind;
    double hz;
    double q;
    double gainDb = 0.0;   // Peak only
};

// A buzzer's acoustic response: up to kMaxStages stages and the output gain
// after them. The empty one is the drive line as-is (after the DC blocker).
struct Transducer {
    std::span<const TransducerStage> stages;
    double gain = 0.6;   // a full-swing square wave at about +-0.3 of full scale
};

class PiezoSampler {
public:
    static constexpr int kDefaultSampleRate = 48000;
    static constexpr int kMaxStages = 3;

    explicit PiezoSampler(double cpuHz, Transducer transducer = {}, int sampleRate = kDefaultSampleRate);

    // Switches the acoustic model; tests that measure the drive signal's
    // pitch and timing take the empty one.
    void setTransducer(Transducer transducer);

    int sampleRate() const { return m_sampleRate; }

    // The drive line's level, from the next advance() on.
    void setLevel(bool high) {
        if (high != m_level) ++m_edges;
        m_level = high;
    }
    bool level() const { return m_level; }
    // Level changes so far: tells "the buzzer sounds" from an idle loop
    // without decoding any audio.
    std::uint64_t edgeCount() const { return m_edges; }

    // Credits `cycles` CPU cycles at the current level, emitting every
    // sample whose interval completes.
    void advance(std::uint32_t cycles) {
        double remaining = static_cast<double>(cycles);
        while (m_phase + remaining >= m_cyclesPerSample) {
            const double take = m_cyclesPerSample - m_phase;
            if (m_level) m_area += take;
            remaining -= take;
            emitSample();
        }
        m_phase += remaining;
        if (m_level) m_area += remaining;
    }

    // Moves up to `max` of the oldest buffered samples into `out` and
    // returns how many were written.
    std::size_t drain(std::int16_t* out, std::size_t max);
    // What drain() could return right now.
    std::size_t available() const { return m_count; }
    // Throws away everything buffered (fast-forward, model switch).
    void discard() {
        m_head = 0;
        m_count = 0;
    }

    // The machine state, for a product's state records.
    template <class Io>
    void stateIo(Io& io) {
        io(m_level)(m_edges)(m_phase)(m_area)(m_hpPrevIn)(m_hpPrevOut);
        for (Biquad& b : m_stages) io(b.z1)(b.z2);
        io.fixed(m_ring);
        io(m_head)(m_count);
    }

private:
    // Transposed direct form II; coefficients normalized so a0 = 1.
    struct Biquad {
        double b0{1}, b1{0}, b2{0}, a1{0}, a2{0};
        double z1{0}, z2{0};
        double process(double x) {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    void emitSample();

    double m_cyclesPerSample;
    int m_sampleRate;
    double m_hpCoeff;   // DC blocker pole: y = x - x1 + R*y1

    bool m_level{false};
    std::uint64_t m_edges{0};
    double m_phase{0.0};   // cycles into the current sample interval
    double m_area{0.0};    // cycles of that interval spent high
    double m_hpPrevIn{0.0};
    double m_hpPrevOut{0.0};

    Biquad m_stages[kMaxStages];
    int m_stageCount{0};
    double m_gain{0.0};

    // Fixed-capacity ring (~1 s): the oldest samples are dropped when no
    // one drains (headless runs, a stalled UI).
    std::vector<std::int16_t> m_ring;
    std::size_t m_head{0};    // index of the oldest sample
    std::size_t m_count{0};
};

} // namespace calcu::machine
