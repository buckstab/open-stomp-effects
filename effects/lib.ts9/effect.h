// TS9 - an op-amp overdrive modeled on the classic green "Screamer" circuit.
// Layout follows the open-stomp-effects convention: one header, one effect.
//
// The DSP lives in ts9::Core, which has no dependency on the firmware SDK, so it
// can be unit-tested on a PC. The SDK glue is at the bottom of the file.
//
// How the circuit is modeled
//   input buffer  -> DC blocker (~20 Hz)
//   clipping stage-> non-inverting op-amp. Gain network to ground is 4.7k + 47n,
//                    so only content above ~720 Hz is amplified; lows pass at
//                    unity. Feedback is (51k + Drive pot) in parallel with 51p
//                    and a pair of silicon diodes.
//   tone stage    -> tilt around ~720 Hz
//   output        -> Level, then a soft limiter so hot settings never hit +6 dBFS.
//
// License: GPL-3.0, as the rest of this repository.

#include "os/osfx.h"   // NOTE: generated templates start with a different include; see README.

#include <cmath>
#include <cstdint>

namespace ts9 {

constexpr float kPi = 3.14159265358979f;

// Rational tanh approximation (Pade 3/3 style), clamped so it never overshoots.
inline float fastTanh(float x) {
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// Zero-delay-feedback one-pole low-pass (trapezoidal integrator). HP = x - LP.
struct OnePole {
    float g = 0.0f;   // tan(pi fc / fs) / (1 + tan(pi fc / fs))
    float s = 0.0f;   // integrator state

    void setCutoff(float fc, float fs) {
        const float t = std::tan(kPi * fc / fs);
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

class Core {
public:
    // Circuit values of the clipping stage.
    static constexpr float kRg      = 4700.0f;      // gain resistor to ground
    static constexpr float kCg      = 47e-9f;       // gain capacitor to ground (-> ~720 Hz)
    static constexpr float kRfFixed = 51000.0f;     // fixed feedback resistor
    static constexpr float kRDrive  = 500000.0f;    // Drive pot
    static constexpr float kCf      = 51e-12f;      // feedback cap (rolls off the top)
    static constexpr float kDiodeV  = 0.35f;        // diode limit, in this effect's signal units

    void prepare(float sampleRate) {
        fs_ = sampleRate;
        dcBlock_.setCutoff(20.0f, fs_);
        gainHp_.setCutoff(1.0f / (2.0f * kPi * kRg * kCg), fs_);
        toneLp_.setCutoff(720.0f, fs_);
        outLp_.setCutoff(0.45f * fs_ > 9000.0f ? 9000.0f : 0.45f * fs_, fs_);
        dcBlock_.reset(); gainHp_.reset(); fbLp_.reset(); toneLp_.reset(); outLp_.reset();
        setDrive(drive_);
        setTone(tone_);
        setLevel(level_);
    }

    // All knobs are 0..1. Call from the control path, not per sample.
    void setDrive(float d) {
        drive_ = clamp01(d);
        const float rf = kRfFixed + drive_ * kRDrive;
        clipGain_ = rf / kRg;                              // 10.9x .. 117x on the highs
        float fc = 1.0f / (2.0f * kPi * rf * kCf);         // 61 kHz .. 5.7 kHz
        const float fcMax = 0.4f * fs_;                    // stay below Nyquist
        if (fc > fcMax) fc = fcMax;
        fbLp_.setCutoff(fc, fs_);
    }
    void setTone(float t) {
        tone_ = clamp01(t);
        hiGain_ = 0.25f + 1.5f * tone_;                    // -12 dB .. +4.9 dB above 720 Hz
    }
    void setLevel(float l) {
        level_ = clamp01(l);
        outGain_ = 2.0f * level_ * level_;                 // 0.5 = about input level, 1.0 = +6 dB
    }

    inline float process(float in) {
        // Input buffer + DC blocker.
        const float x = in - dcBlock_.lowpass(in);

        // Clipping stage. Current into the gain network = highpassed input / Rg.
        const float hp = x - gainHp_.lowpass(x);
        float v = fbLp_.lowpass(hp * clipGain_);           // feedback cap
        v = kDiodeV * fastTanh(v / kDiodeV);               // diode pair
        const float y = x + v;                             // non-inverting: dry + clipped

        // Tone: tilt around 720 Hz.
        const float lo = toneLp_.lowpass(y);
        float out = lo + hiGain_ * (y - lo);

        // Gentle roll-off of fizz, then Level.
        out = outLp_.lowpass(out) * outGain_;

        return softLimit(out);
    }

private:
    static float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

    // Transparent below 0.8, smoothly saturates toward 1.0 above it.
    static inline float softLimit(float x) {
        const float a = x < 0.0f ? -x : x;
        if (a <= 0.8f) return x;
        const float y = 0.8f + 0.2f * fastTanh((a - 0.8f) / 0.2f);
        return x < 0.0f ? -y : y;
    }

    float fs_ = 48000.0f;
    float drive_ = 0.5f, tone_ = 0.5f, level_ = 0.5f;
    float clipGain_ = 1.0f, hiGain_ = 1.0f, outGain_ = 1.0f;
    OnePole dcBlock_, gainHp_, fbLp_, toneLp_, outLp_;
};

} // namespace ts9

// ---------------------------------------------------------------------------
// SDK glue. The block below is a PLACEHOLDER shape: replace it with the one that
// `osfx.py new "TS9" --kind drive --author <you>` generates (same OS_EFFECT, name,
// kind, version, author and knob declarations), and call ts9::Core from its
// prepare / knob / process hooks. Nothing above this line needs to change.
// ---------------------------------------------------------------------------
OS_EFFECT(Ts9) {
    OS_ID("lib.ts9");
    OS_NAME("TS9");
    OS_KIND(drive);
    OS_VERSION(1);
    OS_AUTHOR("your-name");

    OS_KNOB(drive, "Drive", 0.5f);
    OS_KNOB(tone,  "Tone",  0.5f);
    OS_KNOB(level, "Level", 0.5f);

    ts9::Core core;

    void prepare(float sampleRate) { core.prepare(sampleRate); }

    void process(const float* in, float* out, int n) {
        core.setDrive(knob(drive));
        core.setTone(knob(tone));
        core.setLevel(knob(level));
        for (int i = 0; i < n; ++i) out[i] = core.process(in[i]);
    }
};
