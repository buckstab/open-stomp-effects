/* Caverns Delay: a warm tape-style delay, the delay side of the Keeley Caverns Delay Reverb V2 (Time, Repeats, Blend,
 * Rate and a 3-way modulation switch). Keeley publishes no schematic or algorithm, so this is built from what the
 * pedal is documented to do (its "Magnetic Echo" circuit, an emulation of a tape delay), not from its code. Full scale
 * is 1.0. It follows the structure of the Duck Delay, and like it returns only the repeats: the dry signal passes by
 * itself, at full level.
 *
 * The delay: one line, 30 to 650 ms, its repeats fed back through a warm roll-off (two one-pole low-passes at
 * 4.5 kHz) and a low cut (40 Hz), and a soft ceiling at full scale (os::sat) so the loop saturates like tape rather
 * than blowing up. Time glides to its new value over a quarter of a second, so turning it bends the repeats' pitch.
 *
 *   Time      30 .. 650 ms
 *   Repeats   0 to 105 % feedback (a little over unity at the top: self-oscillation)
 *   Blend     the repeats' level
 *   Mod       the 3-way switch: Off, Light or Deep wow and flutter on the delay time, +-0.3 % or +-1 % of it (a 6.5 Hz
 *             flutter, a fifth as deep, comes with it)
 *   Rate      the wow's speed, 0.1 .. 6 Hz
 *
 * Stereo: fed the mix of both sides; the repeats go to both sides alike. A mono block plays them as they are. The
 * ranges, the roll-offs, the modulation depths and the 105 % are this model's choices. Not modeled: the pedal's
 * Trails/true bypass switch. The Caverns' reverb is a separate effect (Caverns Reverb), as on the pedal it follows
 * the delay: put it after this one to have the repeats echo into the room. */
#pragma once
#include "os/osfx.h"

struct CavernsDelay : os::Effect<CavernsDelay> {
    static constexpr os::Info info = os::Info{"Caverns Delay", os::Kind::Delay}.id("lib.caverns-delay")
                                         .author("Open Stomp").ring_out().stereo();
    static constexpr const char *MODS[3] = {"Off", "Light", "Deep"};

    os::Knob time{"Time", 30.0f, 650.0f, 300.0f, os::Unit::ms, os::Taper::Log, os::Glide::None};
    os::Knob repeats{"Repeats", 0.0f, 1.0f, 0.35f, os::Unit::Percent};
    os::Knob blend{"Blend", 0.0f, 1.0f, 0.4f, os::Unit::Percent};
    os::Knob rate{"Rate", 0.1f, 6.0f, 0.8f, os::Unit::Hz, os::Taper::Log};
    os::Knob mod{"Mod", MODS, 3, 1};

    static constexpr float REPEATS_MAX = 1.05f;                          /* the feedback gain at Repeats full */
    static constexpr float TAPE_HZ = 4500.0f, LOCUT_HZ = 40.0f;
    static constexpr float SOFT = 1.0f;                                  /* full scale: where the loop's feedback flattens */
    static constexpr float WOW[3] = {0.0f, 0.003f, 0.010f};              /* the 3-way switch, as a fraction of the delay */
    static constexpr float FLUTTER_HZ = 6.5f, FLUTTER_RATIO = 0.2f;

    os::DelayLine line;
    os::LowPass1 tape1, tape2, locut;
    float d = -1.0f, target = 0.0f, glide = 0.0f;                        /* the delay in samples now, its target, its speed */
    float wow_ph = 0.0f, wow_inc = 0.0f, flutter_ph = 0.0f, flutter_inc = 0.0f;
    float wow_depth = 0.0f;                                              /* the switch's setting */

    static float tri(float p) { return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; }      /* -1 to 1 */
    static float smooth(float v) { return v * (1.5f - 0.5f * v * v); }                       /* a triangle made round */

    void init(os::Host &host)
    {
        line.init(host, (int)(0.7f * fs()) + 8);                /* 700 ms: 650, and the modulation's swing */
        tape1.set(TAPE_HZ, fs());
        tape2.set(TAPE_HZ, fs());
        locut.set(LOCUT_HZ, fs());
        glide = 1.0f / (0.25f * fs());
        flutter_inc = FLUTTER_HZ / fs();
    }
    void knobs_changed() { wow_depth = WOW[mod.index()]; }
    void block()
    {
        float ms = time, r = rate;
        target = ms * 0.001f * fs();
        if (d < 0.0f) d = target;
        wow_inc = r / fs();
    }
    float tick(float in)                                                /* one sample in; the repeats, at their Blend */
    {
        float fb = REPEATS_MAX * ramp(repeats), bl = ramp(blend);
        d += (target - d) * glide;
        wow_ph += wow_inc;
        if (wow_ph >= 1.0f) wow_ph -= 1.0f;
        flutter_ph += flutter_inc;
        if (flutter_ph >= 1.0f) flutter_ph -= 1.0f;
        float wob = wow_depth * (smooth(tri(wow_ph)) + FLUTTER_RATIO * smooth(tri(flutter_ph)));
        float repeat = tape2.tick(tape1.tick(line.tapf(d * (1.0f + wob))));
        line.in(SOFT * os::sat((in + fb * locut.hp(repeat)) * (1.0f / SOFT)));
        return repeat * bl;
    }
    float sample(float in) { return tick(in); }                         /* a mono block */
    void sample(float &l, float &r)
    {
        float e = tick(0.5f * (l + r));
        l = r = e;
    }
};
OS_EFFECT(CavernsDelay)
