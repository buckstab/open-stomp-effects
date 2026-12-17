// BOSS DS-1 (post-1994 DS-1A) inspired Open Stomp DSP model.
// Based on circuit stages/component values; not a transistor-level SPICE solver.
// GPL-3.0-or-later. Floats only, no heap, no libm.
#include "os/osfx.h"

namespace ds1a {
constexpr float pi = 3.14159265358979323846f;
inline float clamp(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float absval(float x) { return x < 0.0f ? -x : x; }
inline float tanApprox(float x) {
    const float x2 = x * x;
    return x * (945.0f - 105.0f*x2 + x2*x2) / (945.0f - 420.0f*x2 + 15.0f*x2*x2);
}
struct OnePole {
    float g = 0.0f, s = 0.0f;
    void setCutoff(float hz, float sr) {
        hz = clamp(hz, 0.0f, 0.25f*sr);
        const float t = tanApprox(pi*hz/sr);
        g = t/(1.0f+t);
    }
    float lowpass(float x) {
        const float v = (x-s)*g;
        const float y = s+v;
        s = y+v;
        return y;
    }
    void reset() { s = 0.0f; }
};
// Voltage-dependent diode conduction model. Returns junction voltage,
// using a stable bounded iteration of a series-R / antiparallel diode node.
// Approximate Si diode law above turn-on; the physical circuit is more complex.
inline float diodeNode(float drive, float prior, float gCap) {
    // Junction capacitor C10 = 10 nF and R14 = 2.2 k form a leaky integrator.
    // Solve conduction by gently compressing the one-pole proposed voltage.
    const float candidate = prior + gCap*(drive-prior);
    const float a = absval(candidate);
    // Linear 0.7 V knee with small series resistance, limits to ~0.76 V.
    if (a <= 0.62f) return candidate;
    const float excess = a-0.62f;
    const float limited = 0.62f + 0.14f*excess/(0.14f+excess);
    return candidate < 0.0f ? -limited : limited;
}
} // namespace ds1a

struct Ds1a : os::Effect<Ds1a> {
    static constexpr os::Info info = os::Info{"DS-1A", os::Kind::Drive}
        .id("lib.ds1a").author("Open Stomp");
    os::Knob distortion{"Distortion", 0.0f, 1.0f, 0.5f, os::Unit::Percent};
    os::Knob tone{"Tone", 0.0f, 1.0f, 0.5f, os::Unit::Percent};
    os::Knob level{"Level", 0.0f, 1.0f, 0.5f, os::Unit::Percent};

    static constexpr float R13 = 4700.0f, Rdist = 100000.0f, C8 = 0.47e-6f;
    static constexpr float R14 = 2200.0f, C10 = 10e-9f;
    static constexpr float kBooster = 56.0f;

    ds1a::OnePole inputHp, preHp1, preHp2, interHp;
    ds1a::OnePole opGainHp, feedbackLp, bassLp, trebleLp, outputHp;
    float driveGain = 1.0f, toneLo = 0.5f, toneHi = 0.5f, outGain = 0.25f;
    float diodeState = 0.0f, diodeG = 0.0f;

    void init(os::Host &) {
        const float sr = fs();
        inputHp.setCutoff(7.2f, sr); // C1=47 nF, R2=470k
        preHp1.setCutoff(3.3f, sr); // C2=0.47 uF, R4=100k
        preHp2.setCutoff(33.0f, sr); // C3=47 nF, R5=100k
        interHp.setCutoff(23.0f, sr); // C5=68 nF, R10=100k
        feedbackLp.setCutoff(12000.0f, sr); // approximate C7 feedback compensation
        bassLp.setCutoff(1.0f/(2.0f*ds1a::pi*6800.0f*0.1e-6f), sr);
        trebleLp.setCutoff(1.0f/(2.0f*ds1a::pi*6800.0f*0.022e-6f), sr);
        outputHp.setCutoff(7.2f, sr);
        // R14/C10 has a 7.23 kHz small-signal time constant.
        const float fc = 1.0f/(2.0f*ds1a::pi*R14*C10);
        const float capped = ds1a::clamp(fc, 0.0f, 0.25f*sr);
        const float t = ds1a::tanApprox(ds1a::pi*capped/sr);
        diodeG = t/(1.0f+t);
    }
    void reset() {
        inputHp.reset(); preHp1.reset(); preHp2.reset(); interHp.reset();
        opGainHp.reset(); feedbackLp.reset(); bassLp.reset();
        trebleLp.reset(); outputHp.reset(); diodeState=0.0f;
    }
    void knobs_changed() {
        const float d = ds1a::clamp(static_cast<float>(distortion), 0.0f, 1.0f);
        const float t = ds1a::clamp(static_cast<float>(tone), 0.0f, 1.0f);
        const float l = ds1a::clamp(static_cast<float>(level), 0.0f, 1.0f);
        // VR1 is 100 kOhm. Non-inverting gain = 1 + VR1/R13.
        // Squared taper approximates audio-taper knob behavior.
        const float vr = Rdist*d*d;
        driveGain = 1.0f+vr/R13; // 1 to 22.28
        // C8/R13 feedback branch: max incremental gain above 72 Hz.
        opGainHp.setCutoff(1.0f/(2.0f*ds1a::pi*R13*C8), fs());
        toneLo = 1.0f-t;
        toneHi = t;
        outGain = l*l; // level attenuator
    }
    float sample(float in) {
        // Q1 input buffer, then capacitively coupled Q2 transistor booster.
        float x = in-inputHp.lowpass(in);
        x -= preHp1.lowpass(x);
        x -= preHp2.lowpass(x);

        // Q2 inverts common-emitter output. Bias at ~5.8 V means clipped
        // collector swing is asymmetric: -1.3 V / +3.2 V about that bias.
        const float raw = -kBooster*x;
        const float boosted = ds1a::clamp(raw, -1.3f, 3.2f);
        x = boosted-interHp.lowpass(boosted);
        // Op-amp non-inverting gain. C8/R13 leaves low bass substantially
        // less amplified. C7 approximated as HF compensation.
        const float band = x-opGainHp.lowpass(x);
        const float amp = feedbackLp.lowpass(x+(driveGain-1.0f)*band);
        // D4+D5 grounded anti-parallel clamp with associated R14/C10.
        diodeState = ds1a::diodeNode(amp, diodeState, diodeG);
        // C12/R16 low branch + C11/R17 high branch: Big-Muff-style scoop.
        const float low = bassLp.lowpass(diodeState);
        const float high = diodeState-trebleLp.lowpass(diodeState);
        // Passive network insertion loss. A fixed approximate 0.45 scale
        // does not replace precise loading by VR3 and VR2.
        float out = 0.45f*outGain*(toneLo*low+toneHi*high);
        out -= outputHp.lowpass(out);
        return ds1a::clamp(out, -1.0f, 1.0f);
    }
};
OS_EFFECT(Ds1a)
