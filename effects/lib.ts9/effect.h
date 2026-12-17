// TS9 - an op-amp overdrive modeled on the classic green "Screamer" circuit.
//
// Written for the Open Stomp effect SDK: one struct per effect, knobs as members,
// OS_EFFECT(...) after the struct. Floats only, no libm, no heap.
//
// How the circuit is modeled
//   input buffer  -> DC blocker (~20 Hz)
//   clipping stage-> non-inverting op-amp. The gain network to ground is 4.7k + 47n,
//                    so only content above ~720 Hz is amplified; lows pass at unity.
//                    Feedback is (51k + Drive pot) in parallel with 51p and a diode pair.
//   tone stage    -> tilt around ~720 Hz
//   output        -> fizz filter, Level, then a soft limiter.
//
// License: GPL-3.0, as the rest of this repository.

#include "os/osfx.h"

namespace ts9 {

constexpr float kPi = 3.14159265358979f;

// Rational tanh approximation, clamped so it never overshoots.
inline float fastTanh(float x) {
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// tan(x) by a Pade [5/4] approximation; accurate to well under 0.1 % for 0 <= x <= 0.8.
inline float tanApprox(float x) {
    const float x2 = x * x;
    return x * (945.0f - 105.0f * x2 + x2 * x2) / (945.0f - 420.0f * x2 + 15.0f * x2 * x2);
}

// Zero-delay-feedback one-pole low-pass (trapezoidal integrator). High part = x - low part.
struct OnePole {
    float g = 0.0f;   // t / (1 + t), with t = tan(pi fc / fs)
    float s = 0.0f;   // integrator state

    void setCutoff(float fc, float fs) {
        const float fcMax = 0.25f * fs;          // keeps tanApprox in its accurate range
        if (fc > fcMax) fc = fcMax;
        const float t = tanApprox(kPi * fc / fs);
        g = t / (1.0f + t);
    }
    inline float lowpass(float x) {
        const float v = (x - s) * g;
        const float y = v + s;
        s = y + v;
        return y;
    }
    void reset() { s = 0.0f; }
};

} // namespace ts9

struct Ts9 : os::Effect<Ts9> {
    static constexpr os::Info info =
        os::Info{"TS9", os::Kind::Drive}.id("lib.ts9").author("Open Stomp");

    os::Knob drive{"Drive", 0.0f, 1.0f, 0.5f, os::Unit::Percent};
    os::Knob tone{"Tone", 0.0f, 1.0f, 0.5f, os::Unit::Percent};
    os::Knob level{"Level", 0.0f, 1.0f, 0.5f, os::Unit::Percent};

    // Circuit values of the clipping stage.
    static constexpr float kRg      = 4700.0f;     // gain resistor to ground
    static constexpr float kCg      = 47e-9f;      // gain capacitor to ground (-> ~720 Hz)
    static constexpr float kRfFixed = 51000.0f;    // fixed feedback resistor
    static constexpr float kRDrive  = 500000.0f;   // Drive pot
    static constexpr float kCf      = 51e-12f;     // feedback cap (rolls off the top)
    static constexpr float kDiodeV  = 0.35f;       // diode limit, in this effect's signal units

    ts9::OnePole dcBlock, gainHp, fbLp, toneLp, outLp;
    float clipGain = 1.0f, hiGain = 1.0f, outGain = 1.0f;

    void init(os::Host &) {
        dcBlock.setCutoff(20.0f, fs());
        gainHp.setCutoff(1.0f / (2.0f * ts9::kPi * kRg * kCg), fs());
        toneLp.setCutoff(720.0f, fs());
        outLp.setCutoff(9000.0f, fs());
    }

    void reset() {
        dcBlock.reset(); gainHp.reset(); fbLp.reset(); toneLp.reset(); outLp.reset();
    }

    // Runs at a block's start, when a knob has moved (and before the first block).
    void knobs_changed() {
        const float d = drive;
        const float t = tone;
        const float l = level;

        const float rf = kRfFixed + d * kRDrive;
        clipGain = rf / kRg;                                   // 10.9x .. 117x on the highs
        fbLp.setCutoff(1.0f / (2.0f * ts9::kPi * rf * kCf), fs());  // 61 kHz .. 5.7 kHz, capped

        hiGain = 0.25f + 1.5f * t;                             // -12 dB .. +4.9 dB above 720 Hz
        outGain = 2.0f * l * l;                                // 0.5 = about input level, 1.0 = +6 dB
    }

    float sample(float in) {
        // Input buffer + DC blocker.
        const float x = in - dcBlock.lowpass(in);

        // Clipping stage. Current into the gain network = high-passed input / Rg.
        const float hp = x - gainHp.lowpass(x);
        float v = fbLp.lowpass(hp * clipGain);                 // feedback cap
        v = kDiodeV * ts9::fastTanh(v / kDiodeV);              // diode pair
        const float y = x + v;                                 // non-inverting: dry + clipped

        // Tone: tilt around 720 Hz.
        const float lo = toneLp.lowpass(y);
        float out = lo + hiGain * (y - lo);

        // Gentle roll-off of fizz, then Level.
        out = outLp.lowpass(out) * outGain;

        // Soft limiter: transparent below 0.8, smoothly saturates toward 1.0 above it.
        const float a = out < 0.0f ? -out : out;
        if (a > 0.8f) {
            const float lim = 0.8f + 0.2f * ts9::fastTanh((a - 0.8f) / 0.2f);
            out = out < 0.0f ? -lim : lim;
        }
        return out;
    }
};
OS_EFFECT(Ts9)
