/* Keeley Caverns V2-inspired Magnetic Echo delay, standalone Open Stomp effect.
 * Adapted from the supplied Caverns effect.h. Wet-only output; host supplies dry.
 * This is a behavioral approximation, not Keeley's original firmware or circuit.
 */
#pragma once
#include "os/osfx.h"

struct CavernsDelay : os::Effect<CavernsDelay> {
    static constexpr os::Info info = os::Info{"Caverns Delay", os::Kind::Delay}
        .id("lib.caverns-delay").author("Open Stomp").ring_out().stereo();
    static constexpr const char *DMODS[3] = {"Off", "Light", "Deep"};

    os::Knob time{"Time", 30.0f, 650.0f, 300.0f, os::Unit::ms, os::Taper::Log, os::Glide::None};
    os::Knob repeats{"Repeats", 0.0f, 1.0f, 0.35f, os::Unit::Percent};
    os::Knob delay_blend{"Delay Blend", 0.0f, 1.0f, 0.4f, os::Unit::Percent};
    os::Knob delay_rate{"Delay Rate", 0.1f, 6.0f, 0.8f, os::Unit::Hz, os::Taper::Log};
    os::Knob delay_mod{"Delay Mod", DMODS, 3, 1};

    static constexpr float REPEATS_MAX = 1.05f;
    static constexpr float TAPE_HZ = 4500.0f, LOCUT_HZ = 40.0f;
    static constexpr float SOFT = 1.0f;
    static constexpr float WOW[3] = {0.0f, 0.003f, 0.010f};
    static constexpr float FLUTTER_HZ = 6.5f, FLUTTER_RATIO = 0.2f;

    os::DelayLine dline;
    os::LowPass1 tape1, tape2, tape_lo;
    float d = -1.0f, target = 0.0f, glide = 0.0f;
    float wow_ph = 0.0f, wow_inc = 0.0f, flutter_ph = 0.0f, flutter_inc = 0.0f;
    float wow_depth = 0.0f;

    static float tri(float p) { return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; }
    static float smooth(float v) { return v * (1.5f - 0.5f * v * v); }

    void init(os::Host &h)
    {
        dline.init(h, (int)(0.7f * fs()) + 8);
        tape1.set(TAPE_HZ, fs());
        tape2.set(TAPE_HZ, fs());
        tape_lo.set(LOCUT_HZ, fs());
        glide = 1.0f / (0.25f * fs());
        flutter_inc = FLUTTER_HZ / fs();
    }
    void reset()
    {
        dline.clear();
        tape1.reset(); tape2.reset(); tape_lo.reset();
        d = -1.0f;
        target = 0.0f;
        wow_ph = flutter_ph = 0.0f;
    }
    void knobs_changed()
    {
        wow_depth = WOW[delay_mod.index()];
    }
    void block()
    {
        target = (float)time * 0.001f * fs();
        if (d < 0.0f) d = target;
        wow_inc = (float)delay_rate / fs();
    }
    /* Return only the delayed signal. The host mixes in the dry signal. */
    float process(float in)
    {
        float fb = REPEATS_MAX * ramp(repeats);
        float blend = ramp(delay_blend);
        d += (target - d) * glide;
        wow_ph += wow_inc;
        if (wow_ph >= 1.0f) wow_ph -= 1.0f;
        flutter_ph += flutter_inc;
        if (flutter_ph >= 1.0f) flutter_ph -= 1.0f;
        float mod = wow_depth * (smooth(tri(wow_ph)) +
                                  FLUTTER_RATIO * smooth(tri(flutter_ph)));
        float repeat = tape2.tick(tape1.tick(dline.tapf(d * (1.0f + mod))));
        dline.in(SOFT * os::sat((in + fb * tape_lo.hp(repeat)) / SOFT));
        return repeat * blend;
    }
    float sample(float in) { return process(in); }
    void sample(float &left, float &right)
    {
        float wet = process(0.5f * (left + right));
        left = wet;
        right = wet;
    }
};
OS_EFFECT(CavernsDelay)
