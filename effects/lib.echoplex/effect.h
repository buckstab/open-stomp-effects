/* Echoplex: a tape echo, after the Dunlop EP103 Echoplex Delay (the EP-3 in a pedal: Delay, Sustain and Volume,
 * and an Age mode on the Volume knob's push). Dunlop publishes no schematic or algorithm, so this is built from what
 * the pedal is documented to do and from how tape echoes behave. Full scale is 1.0.
 *
 * The dry signal is left alone: the pedal's dry path is analog and untouched, and everything below is only in the
 * repeats. Like the Duck Delay, this returns only the repeats: the dry signal passes by itself, at full level.
 *
 * The delay: one line, 40 to 750 ms, its repeats fed back through the tape's roll-off: two one-pole low-passes, and a
 * low cut (40 Hz) that keeps DC out of the loop. Turning Delay bends the pitch of what is in the line, as on a tape
 * machine whose motor is changing speed: the time glides to its new value over a quarter of a second.
 *
 * Sustain: how many repeats, 0 to 105 % feedback (a little over unity at the top). Everything fed to the line goes
 * through a soft ceiling (os::sat), the tape's own, so at the top the repeats run away into self-oscillation and hold
 * there instead of blowing up.
 *
 * Volume: how loud the repeats are, mixed in on top of the full dry signal.
 *
 * Age: the pedal's Age mode, on its own knob here. At zero it is a factory-fresh machine: bright, clear tape (9 kHz) with
 * a subtle wow (0.8 Hz) and flutter (7.3 Hz) on the delay time, 0.15 % and 0.03 % of it. Turning it up darkens the
 * repeats (down to 1.8 kHz), lowers the tape's ceiling so it saturates more (to a third of full scale) and swings
 * the wow and flutter up to six times as far: the tape distress.
 *
 * Mono, as the pedal's signal path is. The tap tempo input (up to four seconds) and the internal stereo switch are
 * not modeled, nor is the tonal conditioning the delay signal gets from the EP-3's preamp, which Dunlop does not
 * describe. The bandwidths, the wow and flutter and the saturation are this model's choices. */
#pragma once
#include "os/osfx.h"

struct Echoplex : os::Effect<Echoplex> {
    static constexpr os::Info info = os::Info{"Echoplex-3", os::Kind::Delay}.id("lib.echoplex").author("Open Stomp")
                                         .ring_out();

    os::Knob delay{"Delay", 40.0f, 750.0f, 300.0f, os::Unit::ms, os::Taper::Log, os::Glide::None};
    os::Knob sustain{"Sustain", 0.0f, 1.0f, 0.4f, os::Unit::Percent};
    os::Knob volume{"Volume", 0.0f, 1.0f, 0.5f, os::Unit::Percent};
    os::Knob age{"Age", 0.0f, 1.0f, 0.0f, os::Unit::Percent};

    static constexpr float SUSTAIN_MAX = 1.05f;                  /* the feedback gain at Sustain full */
    static constexpr float HI_HZ = 9000.0f, AGE_DARK = 4.0f;     /* the roll-off: HI_HZ / (1 + AGE_DARK x Age) */
    static constexpr float LOCUT_HZ = 40.0f;
    static constexpr float AGE_SAT = 2.0f;                       /* the tape's ceiling: 1 / (1 + AGE_SAT x Age) */
    static constexpr float WOW_HZ = 0.8f, WOW = 0.0015f;         /* rate; width as a fraction of the delay */
    static constexpr float FLUTTER_HZ = 7.3f, FLUTTER = 0.0003f;
    static constexpr float AGE_MOD = 5.0f;                       /* Age full: 1 + AGE_MOD times the wow and flutter */

    os::DelayLine line;
    os::LowPass1 hicut1, hicut2, locut;
    float d = -1.0f, target = 0.0f, glide = 0.0f;               /* the delay in samples now, its target, its speed */
    float wow_ph = 0.0f, wow_inc = 0.0f, flutter_ph = 0.0f, flutter_inc = 0.0f;
    float sat_v = 1.0f, mod_scale = 1.0f;                        /* the tape's ceiling, and the Age's swing of the modulation */

    static float tri(float p) { return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; }      /* -1 to 1 */
    static float smooth(float t) { return t * (1.5f - 0.5f * t * t); }                       /* a triangle made round */

    void init(os::Host &host)
    {
        line.init(host, (int)(0.8f * fs()) + 8);                /* 800 ms: 750, and the modulation's swing */
        locut.set(LOCUT_HZ, fs());
        glide = 1.0f / (0.25f * fs());
        wow_inc = WOW_HZ / fs();
        flutter_inc = FLUTTER_HZ / fs();
    }
    void knobs_changed()
    {
        float a = age;
        float hz = os::clamp(HI_HZ / (1.0f + AGE_DARK * a), 20.0f, 0.45f * fs());
        hicut1.set(hz, fs());
        hicut2.set(hz, fs());
        sat_v = 1.0f / (1.0f + AGE_SAT * a);
        mod_scale = 1.0f + AGE_MOD * a;
    }
    void block()
    {
        float ms = delay;
        target = ms * 0.001f * fs();
        if (d < 0.0f) d = target;
    }
    float sample(float in)
    {
        float fb = SUSTAIN_MAX * ramp(sustain), vol = ramp(volume);
        d += (target - d) * glide;
        wow_ph += wow_inc;
        if (wow_ph >= 1.0f) wow_ph -= 1.0f;
        flutter_ph += flutter_inc;
        if (flutter_ph >= 1.0f) flutter_ph -= 1.0f;
        float mod = mod_scale * (WOW * smooth(tri(wow_ph)) + FLUTTER * smooth(tri(flutter_ph)));
        float wet = hicut2.tick(hicut1.tick(line.tapf(d * (1.0f + mod))));
        float loop = locut.hp(wet);
        line.in(sat_v * os::sat((in + fb * loop) * (1.0f / sat_v)));
        return wet * vol;                                        /* the repeats only: the dry signal passes by itself */
    }
};
OS_EFFECT(Echoplex)
