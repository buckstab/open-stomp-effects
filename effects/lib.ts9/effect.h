// TS9 - an op-amp overdrive modeled on the Ibanez TS9 "Tube Screamer".
//
// Written for the Open Stomp effect SDK: one struct per effect, knobs as members,
// OS_EFFECT(...) after the struct. Floats only, no libm, no heap.
//
// Circuit model (component values from the published ElectroSmash analysis of the
// Tube Screamer; the TS9 is almost identical to the TS808 inside). Signals are handled
// in volts: 1.0 at the input is taken as 1 V (see kVoltsPerUnit).
//
//   input buffer   -> two high-passes: 20 nF into ~446k (17.8 Hz), 1 uF into 10k (15.9 Hz)
//   clipping stage -> non-inverting op-amp. Gain leg to ground is 4.7k + 47n (720 Hz
//                     high-pass), so lows pass at unity and only the highs are amplified.
//                     Feedback is (51k + Drive pot) || 51 pF || two 1N914-type diodes.
//                     The diodes and the 51 pF cap are solved together every sample, so
//                     the cap smooths the clipped corners the way it does in the pedal.
//   tone / volume  -> 1k + 220n passive low-pass (723 Hz), then the active tone stage:
//                     20k pot, 220R + 220n shelf network, 1k feedback (a real
//                     second-order filter, derived below), then the Level pot.
//   output         -> soft limiter standing in for the output buffer's headroom.
//
// Pots: Drive (500k) and Level (100k) are audio taper; Tone (20k) is linear.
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

// e^x: Pade [3/3] on x/16 followed by four squarings; relative error well under 0.1 %.
inline float fastExp(float x) {
    if (x > 20.0f) x = 20.0f;
    if (x < -20.0f) x = -20.0f;
    const float y = x * (1.0f / 16.0f);
    const float y2 = y * y;
    const float p = 120.0f + 12.0f * y2;
    const float q = y * (60.0f + y2);
    float e = (p + q) / (p - q);
    e *= e; e *= e; e *= e; e *= e;
    return e;
}

// Audio-taper pot as a fraction of its full resistance: about 15 % at mid-rotation.
inline float taper(float x) { return x * x * (0.2f + 0.8f * x); }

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

// Transposed direct form II biquad.
struct Biquad {
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    inline float process(float x) {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = 0.0f; z2 = 0.0f; }
};

// The op-amp feedback network: resistor + capacitor + antiparallel diode pair, driven by
// the current from the gain leg. For a given conductance gt (resistor plus the capacitor's
// trapezoidal companion), the voltage V across it satisfies
//     gt V + 2 Is sinh(V / nVt) = J
// where J is the driving current plus the capacitor's memory. The forward function J(V) is
// tabulated on a uniform voltage grid whenever Drive changes; per sample, V(J) is found by
// a short binary search and one linear interpolation (error under 1 mV).
struct DiodeTable {
    static constexpr int   kPts = 64;
    static constexpr float kDv  = 0.01f;            // grid step in volts (grid tops out at 0.63 V)
    static constexpr float kIs  = 2.52e-9f;         // 1N914 / 1N4148 saturation current
    static constexpr float kNVt = 1.752f * 25.85e-3f; // ideality factor * thermal voltage
    float j[kPts] = {};
    float inv[kPts] = {};

    void build(float gt) {
        const float eStep = fastExp(kDv / kNVt);
        const float emStep = 1.0f / eStep;
        float e = 1.0f, em = 1.0f;
        j[0] = 0.0f;
        for (int k = 1; k < kPts; ++k) {
            e *= eStep;
            em *= emStep;
            j[k] = gt * (static_cast<float>(k) * kDv) + kIs * (e - em);   // 2 Is sinh = Is (e - 1/e)
        }
        for (int k = 0; k < kPts - 1; ++k) inv[k] = 1.0f / (j[k + 1] - j[k]);
        inv[kPts - 1] = 0.0f;
    }

    inline float solve(float jin) const {
        const float a = jin < 0.0f ? -jin : jin;
        float v;
        if (a >= j[kPts - 1]) {
            v = static_cast<float>(kPts - 1) * kDv;      // far beyond any guitar signal
        } else {
            int lo = 0, hi = kPts - 1;
            while (hi - lo > 1) {
                const int mid = (lo + hi) >> 1;
                if (j[mid] <= a) lo = mid; else hi = mid;
            }
            v = (static_cast<float>(lo) + (a - j[lo]) * inv[lo]) * kDv;
        }
        return jin < 0.0f ? -v : v;
    }
};

} // namespace ts9

struct Ts9 : os::Effect<Ts9> {
    static constexpr os::Info info =
        os::Info{"TS9", os::Kind::Drive}.id("lib.ts9").author("Open Stomp");

    os::Knob level{"Level", 0.0f, 1.0f, 0.3f, os::Unit::Percent};
	os::Knob drive{"Drive", 0.0f, 1.0f, 0.3f, os::Unit::Percent};
    os::Knob tone{"Tone", 0.0f, 1.0f, 0.5f, os::Unit::Percent};
    
    // Input buffer.
    static constexpr float kRin     = 446000.0f;   // input impedance of the buffer
    static constexpr float kCin     = 20e-9f;      // C1
    static constexpr float kRbias   = 10000.0f;    // R5 into the op-amp stage
    static constexpr float kCcouple = 1e-6f;       // C2

    // Clipping stage.
    static constexpr float kRg      = 4700.0f;     // gain resistor to ground (R4)
    static constexpr float kCg      = 47e-9f;      // gain capacitor to ground (C3) -> 720 Hz
    static constexpr float kRfFixed = 51000.0f;    // fixed feedback resistor (R6)
    static constexpr float kRDrive  = 500000.0f;   // Drive pot, audio taper
    static constexpr float kCf      = 51e-12f;     // feedback cap (C4)

    // Tone stage.
    static constexpr float kRlp     = 1000.0f;     // R7 of the passive low-pass
    static constexpr float kClp     = 220e-9f;     // C5 -> 723 Hz
    static constexpr float kRshelf  = 220.0f;      // R8
    static constexpr float kCshelf  = 220e-9f;     // C6 -> 3.3 kHz
    static constexpr float kRfb     = 1000.0f;     // op-amp feedback resistor
    static constexpr float kRpot    = 20000.0f;    // Tone pot, linear

    // Level. 1.0 at the input is 1 V in the circuit. kMakeup returns the volume pot's output
    // to digital units and is set so Level 0.5 is about unity at the defaults for a typical
    // guitar signal; Level 1.0 is then about +16 dB, as on the pedal.
    static constexpr float kVoltsPerUnit = 1.0f;
    static constexpr float kMakeup       = 2.5f;

    ts9::OnePole hpIn, hpCouple, gainLp;
    ts9::Biquad toneEq;
    ts9::DiodeTable diodes;
    float gc = 0.0f;          // capacitor companion conductance, 2 Cf fs
    float hist = 0.0f;        // capacitor memory (trapezoidal rule)
    float warpK = 0.0f;       // bilinear constant, matched at 1 kHz
    float outGain = 1.0f;

    void init(os::Host &) {
        hpIn.setCutoff(1.0f / (2.0f * ts9::kPi * kRin * kCin), fs());
        hpCouple.setCutoff(1.0f / (2.0f * ts9::kPi * kRbias * kCcouple), fs());
        gainLp.setCutoff(1.0f / (2.0f * ts9::kPi * kRg * kCg), fs());
        gc = 2.0f * kCf * fs();
        const float w0 = 2.0f * ts9::kPi * 1000.0f;
        float arg = w0 / (2.0f * fs());
        if (arg > 0.78f) arg = 0.78f;
        warpK = w0 / ts9::tanApprox(arg);
    }

    void reset() {
        hpIn.reset(); hpCouple.reset(); gainLp.reset();
        toneEq.reset();
        hist = 0.0f;
    }

    // Runs at a block's start, when a knob has moved (and before the first block).
    void knobs_changed() {
        const float d = drive;
        const float t = tone;
        const float l = level;

        // Clipping feedback network: 51k + Drive pot, gain 1 + Rf/Rg = 12x .. 118x on the highs.
        const float rf = kRfFixed + ts9::taper(d) * kRDrive;
        diodes.build(1.0f / rf + gc);

        // Active tone stage. With u the pot fraction toward the (-) input end (Tone = u) and
        // Puv = Rpot u (1-u), the ideal op-amp gives, for the low-pass node into the stage,
        //   H(s) = (1 + n1 s) / (1 + d1 s + d2 s^2)
        //   n1 = C6 (Puv + R8 + Rfb u)
        //   d1 = C6 (Puv + R8) + R7 C5 + R7 C6 (1 - u)
        //   d2 = R7 C5 C6 (Puv + R8)
        // Tone 0: R8/C6 shunts the low-pass node (second-order roll-off). Tone 1: R8/C6 sets
        // a shelf of 1 + Rfb/R8 above ~3.3 kHz that cancels part of the 723 Hz slope.
        const float u = t;
        const float puv = kRpot * u * (1.0f - u);
        const float n1 = kCshelf * (puv + kRshelf + kRfb * u);
        const float d1 = kCshelf * (puv + kRshelf) + kRlp * kClp + kRlp * kCshelf * (1.0f - u);
        const float d2 = kRlp * kClp * kCshelf * (puv + kRshelf);

        const float k = warpK, k2 = k * k;
        const float a0 = 1.0f + d1 * k + d2 * k2;
        const float r = 1.0f / a0;
        toneEq.b0 = (1.0f + n1 * k) * r;
        toneEq.b1 = 2.0f * r;
        toneEq.b2 = (1.0f - n1 * k) * r;
        toneEq.a1 = (2.0f - 2.0f * d2 * k2) * r;
        toneEq.a2 = (1.0f - d1 * k + d2 * k2) * r;

        outGain = ts9::taper(l) * kMakeup;
    }

    float sample(float in) {
        // Input buffer and coupling: two gentle high-passes.
        float x = in * kVoltsPerUnit;
        x -= hpIn.lowpass(x);
        x -= hpCouple.lowpass(x);

        // Clipping stage. Current in the gain leg = high-passed input / Rg. The op-amp holds
        // its inverting input at x, so that current flows through the feedback network and
        // V (the voltage across it) is what gets added to the input.
        const float ig = (x - gainLp.lowpass(x)) * (1.0f / kRg);
        const float v = diodes.solve(ig + hist);
        hist = 2.0f * gc * v - hist;
        const float y = x + v;                                 // non-inverting: dry + clipped

        // Tone and volume.
        float out = toneEq.process(y) * outGain;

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
