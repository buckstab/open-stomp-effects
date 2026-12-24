// DS-1 - a hard-clipping distortion modeled on the classic orange BOSS DS-1 circuit.
//
// Written for the Open Stomp effect SDK: one struct per effect, knobs as members,
// OS_EFFECT(...) after the struct. Floats only, no libm, no heap.
//
// How the circuit is modeled
//   input buffer   -> DC blocker (~20 Hz)
//   transistor stage-> treble-boosting gain stage with mild, asymmetric saturation.
//   op-amp stage   -> non-inverting. The gain network to ground is 2.2k + 0.47u, so only
//                     content above ~154 Hz is amplified. Feedback is the Distortion pot
//                     (plus a small fixed resistor) in parallel with 100p.
//                     The op-amp is LINEAR until it hits its supply rails.
//   clipper        -> hard clipping by a diode pair to ground AFTER the op-amp, through a
//                     2.2k series resistor with a small cap at the diode node.
//   tone stage     -> passive crossover: a low band (~1 kHz) and a high band (~1.6 kHz),
//                     blended by the Tone knob. The two bands overlap a little, which
//                     gives the mid scoop at noon.
//   output         -> Level, then a soft limiter.
//
// Component values are approximations of the commonly published DS-1 schematic, tuned to
// sound right in this effect's signal units; they are not a component-exact simulation.
//
// License: GPL-3.0, as the rest of this repository.

#include "os/osfx.h"

namespace ds1 {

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

// Hard diode-style clipper with a short smooth knee. Unity slope at the origin, then a cubic
// that flattens exactly at +/-1.5 * lim, where the output reaches +/-lim and stays there.
inline float hardClip(float x, float lim) {
    float u = x / lim;
    if (u > 1.5f) u = 1.5f;
    if (u < -1.5f) u = -1.5f;
    return lim * (u - (4.0f / 27.0f) * u * u * u);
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

} // namespace ds1

struct Ds1 : os::Effect<Ds1> {
    static constexpr os::Info info =
        os::Info{"DS-1", os::Kind::Drive}.id("lib.ds1").author("Open Stomp");

    os::Knob dist{"Distortion", 0.0f, 1.0f, 0.3f, os::Unit::Percent};
    os::Knob level{"Level", 0.0f, 1.0f, 0.3f, os::Unit::Percent};
	os::Knob tone{"Tone", 0.0f, 1.0f, 0.5f, os::Unit::Percent};
    
    // Transistor boost stage.
    static constexpr float kBoostFc   = 600.0f;    // treble boost starts here
    static constexpr float kBoostGain = 3.0f;      // highs get x4 in total (about +12 dB)
    static constexpr float kXtorV     = 1.5f;      // stage headroom, in signal units
    static constexpr float kXtorBias  = 0.15f;     // bias offset: makes the saturation asymmetric

    // Op-amp stage.
    static constexpr float kRg      = 2200.0f;     // gain resistor to ground
    static constexpr float kCg      = 470e-9f;     // gain capacitor to ground (-> ~154 Hz)
    static constexpr float kRfMin   = 100.0f;      // fixed part of the feedback resistance
    static constexpr float kRDist   = 100000.0f;   // Distortion pot
    static constexpr float kCf      = 100e-12f;    // feedback cap (rolls off the top)
    static constexpr float kRail    = 4.0f;        // op-amp swing limit, in signal units

    // Clipper.
    static constexpr float kRClip   = 2200.0f;     // series resistor into the diodes
    static constexpr float kCClip   = 10e-9f;      // cap at the diode node (-> ~7.2 kHz)
    static constexpr float kDiodeV  = 0.5f;        // diode limit, in this effect's signal units

    // Tone crossover.
    static constexpr float kToneLoFc   = 1060.0f;  // low band corner
    static constexpr float kToneHiFc   = 1600.0f;  // high band corner
    static constexpr float kToneMakeup = 1.6f;     // the passive network loses level; make it up

    ds1::OnePole dcBlock, boostLp, dcBlock2, gainHp, fbLp, clipLp, toneLo, toneHi;
    float xtorBiasTanh = 0.0f;
    float clipGain = 1.0f, outGain = 1.0f, toneLoW = 0.5f, toneHiW = 0.5f;

    void init(os::Host &) {
        dcBlock.setCutoff(20.0f, fs());
        boostLp.setCutoff(kBoostFc, fs());
        dcBlock2.setCutoff(15.0f, fs());
        gainHp.setCutoff(1.0f / (2.0f * ds1::kPi * kRg * kCg), fs());
        clipLp.setCutoff(1.0f / (2.0f * ds1::kPi * kRClip * kCClip), fs());
        toneLo.setCutoff(kToneLoFc, fs());
        toneHi.setCutoff(kToneHiFc, fs());
        xtorBiasTanh = ds1::fastTanh(kXtorBias);
    }

    void reset() {
        dcBlock.reset(); boostLp.reset(); dcBlock2.reset(); gainHp.reset();
        fbLp.reset(); clipLp.reset(); toneLo.reset(); toneHi.reset();
    }

    // Runs at a block's start, when a knob has moved (and before the first block).
    void knobs_changed() {
        const float d = dist;
        const float t = tone;
        const float l = level;

        // Audio-taper Distortion pot, approximated by a square law.
        const float rf = kRfMin + d * d * kRDist;
        clipGain = rf / kRg;                                    // ~0.05x .. 45.5x added on the highs
        fbLp.setCutoff(1.0f / (2.0f * ds1::kPi * rf * kCf), fs());  // capped below Nyquist

        toneLoW = kToneMakeup * (1.0f - t);
        toneHiW = kToneMakeup * t;
        outGain = 4.0f * l * l;                                 // 0.5 = unity, 1.0 = +12 dB
    }

    float sample(float in) {
        // Input buffer + DC blocker.
        const float x = in - dcBlock.lowpass(in);

        // Transistor stage: treble boost into a mildly asymmetric saturation.
        const float hpB = x - boostLp.lowpass(x);
        const float vb = x + kBoostGain * hpB;
        float c = kXtorV * (ds1::fastTanh(vb / kXtorV + kXtorBias) - xtorBiasTanh);
        c -= dcBlock2.lowpass(c);                               // coupling cap into the op-amp

        // Op-amp stage: linear gain on the highs, limited only by the supply rails.
        const float hp = c - gainHp.lowpass(c);
        const float v = fbLp.lowpass(hp * clipGain);            // feedback cap
        float amp = c + v;                                      // non-inverting: dry + gained
        amp = kRail * ds1::fastTanh(amp / kRail);               // rail limit

        // Diode pair to ground after the op-amp: hard clipping, then the node cap.
        float clipped = ds1::hardClip(amp, kDiodeV);
        clipped = clipLp.lowpass(clipped);

        // Tone: low band and high band, blended.
        const float lo = toneLo.lowpass(clipped);
        const float hi = clipped - toneHi.lowpass(clipped);
        float out = (toneLoW * lo + toneHiW * hi) * outGain;

        // Soft limiter: transparent below 0.8, smoothly saturates toward 1.0 above it.
        const float a = out < 0.0f ? -out : out;
        if (a > 0.8f) {
            const float lim = 0.8f + 0.2f * ds1::fastTanh((a - 0.8f) / 0.2f);
            out = out < 0.0f ? -lim : lim;
        }
        return out;
    }
};
OS_EFFECT(Ds1)
