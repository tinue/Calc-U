#pragma once
#include "machine/PiezoSampler.hpp"

// The PC-1500's and the PC-1600's buzzers as heard: the acoustic responses
// the library's PiezoSampler applies to their drive lines.

namespace sharp {

using StageKind = calcu::machine::TransducerStage::Kind;

// ── PC-1600 buzzer acoustic response ─────────────────────────────────────
//
// Fitted (least squares, 5 dB rms) to the harmonic levels of real-unit
// microphone recordings of BEEP 1,200,1000 / BEEP 5,200,100 (287 Hz) and
// BEEP 5,50,100 (1038 Hz), each harmonic corrected for the square wave's
// own 1/k fall-off (2026-09-23). Relative to the 2-3 kHz peak the real
// buzzer sits at -52 dB at 287 Hz, -21 dB at 861 Hz, -7 dB at 1.4 kHz,
// then falls to -10..-25 dB over 5-7 kHz. Three RBJ biquads reproduce
// that shape:
//   - a resonant high-pass at 2.1 kHz (Q 3.1): the disc's main resonance
//     plus the steep fall below it,
//   - a second-order high-pass at 520 Hz (Q 0.65),
//   - an overdamped low-pass at 7.3 kHz (Q 0.3): the gentle top roll-off.
// Known gap: the one 1038 Hz fundamental measured ~12 dB above this fit.
// A pitch sweep recorded on the real unit would pin down 0.8-1.4 kHz.
inline constexpr calcu::machine::TransducerStage kPC1600Stages[] = {
    {StageKind::HighPass, 2115.0, 3.07},
    {StageKind::HighPass, 521.0, 0.654},
    {StageKind::LowPass, 7295.0, 0.30},
};
// Output gain after the cascade. The 2.1 kHz resonance makes a tone near
// it (BEEP A=20) ~15 dB louder than a low one, as on the real unit. 0.5
// keeps that one at about -2 dBFS; a typical A=100-255 tone then sits
// around -20 dBFS rms.
inline constexpr calcu::machine::Transducer kPC1600Transducer{kPC1600Stages, 0.5};

// ── PC-1500 buzzer acoustic response ─────────────────────────────────────
//
// Fitted (least squares, 3 dB rms over 0.5-15 kHz) to a real-unit
// recording of a BEEP sweep: tones A = 0..255 step 3, 250 ms each, every
// odd harmonic up to 15 kHz corrected for the square wave's 1/k fall-off
// -- ~2000 points, binned to 1/6 octave (2026-09-23). Relative to the
// 6 kHz peak the real buzzer sits at -50 dB at 530 Hz, -36 dB at 1.1 kHz,
// -12 dB at 2.7 kHz, has a narrow resonance at 3.9 kHz (-3 dB) and a
// broader one at 6.1 kHz, then a -12..-18 dB plateau up to 15 kHz.
// Below ~500 Hz the recording hits its noise floor (< -55 dB). So a low
// BEEP is heard almost entirely through its harmonics: the 7th for A=100,
// the 17th for A=255. Three RBJ biquads:
//   - a resonant high-pass at 3.26 kHz (Q 1.9): the steep ~12 dB/oct
//     rise below the resonances,
//   - a peak at 3.94 kHz (Q 8, +8.6 dB),
//   - a peak at 6.17 kHz (Q 3, +15.2 dB).
inline constexpr calcu::machine::TransducerStage kPC1500Stages[] = {
    {StageKind::HighPass, 3264.0, 1.91},
    {StageKind::Peak, 3937.0, 8.0, 8.56},
    {StageKind::Peak, 6168.0, 3.0, 15.24},
};
// Puts the loudest tone (A=2, 6.3 kHz, on the main resonance) at about
// -2 dBFS; BEEP's default A=8 sits near -7 dBFS rms and a typical
// A=100-255 tone around -20 dBFS rms, as with the PC-1600.
inline constexpr calcu::machine::Transducer kPC1500Transducer{kPC1500Stages, 0.18};

} // namespace sharp
