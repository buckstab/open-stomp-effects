/* Seabee Lite: a bucket-brigade chorus with three modulation modes and a vibrato, after the Beetronics Seabee Lite
 * (Feedback, Rate and Depth, and switches for the Mode, the Filter and Chorus/Vibee, with Rate and Depth boost).
 * Beetronics publishes no schematic, so this is built from what the pedal is documented to do and from how
 * bucket-brigade choruses behave, not from its components. Full scale is 1.0. It follows the structure of the
 * SDK's example effects/ratt2.h (Open Stomp, GPL-3.0): the whole signal passes through, mono.
 *
 * Seven knobs, the build script's limit: Feedback, Rate, Depth, Mode, Vibee, Filter and Boost.
 *
 *   core     one delay line (the bucket brigade), 0.2 .. 19 ms, swept by a wave, fed back on itself, and rolled off
 *            like a BBD (two one-pole low-passes at 7 kHz). The pedal's analog line is not modeled further: no
 *            companding, no clock noise
 *   Mode     the three-way switch:
 *     Flangee   a short delay (2 ms, swept up to +-1.2 ms) with the feedback up to 90 %: a flanger's comb, the
 *               "mutant flange-oid"
 *     Classic   the classic chorus: 9 ms swept up to +-4 ms, feedback up to 60 %
 *     Wobblee   irregular, tape-like, lo-fi modulation: 10 ms swept up to +-6 ms by three waves at once (the Rate, a
 *               little over a third of it and 2.3 times it, at 60, 30 and 10 %), and the wet side rolled off at 3.5 kHz.
 *               Feedback up to 70 %
 *   Feedback  how much of the line comes back: low is a subtle chorus, high pushes into metallic, flanging resonance
 *   Rate      0.1 .. 10 Hz, the wave's speed (the pedal's tap tempo and Hold are not modeled)
 *   Depth     how far the wave sweeps the delay, from still to the widths above
 *   Vibee     the Chorus/Vibee switch: Chorus mixes the dry signal with the wet (-3 dB each); Vibee is fully wet, a
 *             vibrato, and the modulation sounds much more intense
 *   Filter    the three-way switch on the wet signal: BP (a band-pass, 300 Hz .. 2.5 kHz, for midrange emphasis),
 *             Flat, or HP (a high-pass at 400 Hz, a thin, airy chorus). They colour the sound more in Vibee
 *   Boost     the pedal's Rate and Depth boosts, as one switch: Off, Rate (the rate x 2.5), Depth (the depth x 1.5) or
 *             Both
 *
 * Not modeled: the stereo outputs (dry/wet or phase-inverted), the 16 presets, MIDI and the expression input. Every
 * delay, sweep, feedback limit, corner and boost amount is this model's choice. */
#pragma once
#include "os/osfx.h"

struct SeabeeLite : os::Effect<SeabeeLite> {
    static constexpr os::Info info = os::Info{"Seabee Lite", os::Kind::Mod}.id("lib.seabee").author("Open Stomp");
    static constexpr const char *MODES[3] = {"Flangee", "Classic", "Wobblee"};
    static constexpr const char *VIBEE[2] = {"Chorus", "Vibee"};
    static constexpr const char *FILTERS[3] = {"BP", "Flat", "HP"};
    static constexpr const char *BOOSTS[4] = {"Off", "Rate", "Depth", "Both"};
    os::Knob feedback{"Feedback", 0.0f, 1.0f, 0.3f, os::Unit::Percent};
    os::Knob rate{"Rate", 0.1f, 10.0f, 0.8f, os::Unit::Hz, os::Taper::Log};
    os::Knob depth{"Depth", 0.0f, 1.0f, 0.5f, os::Unit::Percent};
    os::Knob mode{"Mode", MODES, 3, 1};
    os::Knob vibee{"Vibee", VIBEE, 2, 0};
    os::Knob filter{"Filter", FILTERS, 3, 1};
    os::Knob boost{"Boost", BOOSTS, 4, 0};

    static constexpr float BASE_MS[3] = {2.0f, 9.0f, 10.0f}, SWEEP_MS[3] = {1.2f, 4.0f, 6.0f};
    static constexpr float FB_MAX[3] = {0.9f, 0.6f, 0.7f};
    static constexpr float MIN_MS = 0.2f;
    static constexpr float BBD_HZ = 7000.0f, LOFI_HZ = 3500.0f;
    static constexpr float BP_LO_HZ = 300.0f, BP_HI_HZ = 2500.0f, BP_NORM = 1.27f, HP_HZ = 400.0f;
    static constexpr float RATE_BOOST = 2.5f, DEPTH_BOOST = 1.5f;
    static constexpr float DRY = 0.70710678f;                            /* Chorus: -3 dB each */

    os::DelayLine dl;
    os::LowPass1 bbd1, bbd2, lofi, bp_lo, bp_hi, hp_f;                   /* (hp_f: its high part is used) */
    os::Smooth depth_s, fb_s;
    float ph = 0.0f, ph2 = 0.0f, ph3 = 0.0f, rate_hz = 0.8f;             /* the waves' phases, and the Rate */
    int mode_idx = 1, filter_idx = 1;
    bool is_vibee = false;
    float rate_mul = 1.0f, depth_mul = 1.0f;

    static float tri(float p) { return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; }      /* -1 to 1 */
    static float smooth(float v) { return v * (1.5f - 0.5f * v * v); }                       /* a triangle made round */
    float msec(float t) { return t * 0.001f * fs(); }                    /* milliseconds in samples */

    void init(os::Host &h)
    {
        dl.init(h, (int)(0.03f * fs()) + 8);                    /* 30 ms: 19, and room */
        bbd1.set(BBD_HZ, fs());
        bbd2.set(BBD_HZ, fs());
        lofi.set(LOFI_HZ, fs());
        bp_lo.set(BP_LO_HZ, fs());
        bp_hi.set(BP_HI_HZ, fs());
        hp_f.set(HP_HZ, fs());
    }
    void reset()                                                         /* (switched on again) */
    {
        bbd1.reset(); bbd2.reset(); lofi.reset(); bp_lo.reset(); bp_hi.reset(); hp_f.reset();
        depth_s.reset(); fb_s.reset();
    }
    void knobs_changed()
    {
        mode_idx = mode.index();
        filter_idx = filter.index();
        is_vibee = vibee.index() != 0;
        int b = boost.index();
        rate_mul = (b == 1 || b == 3) ? RATE_BOOST : 1.0f;
        depth_mul = (b == 2 || b == 3) ? DEPTH_BOOST : 1.0f;
        depth_s.to(os::lin(depth, 0.0f, 1.0f) * depth_mul);
        fb_s.to(FB_MAX[mode_idx] * os::lin(feedback, 0.0f, 1.0f));
    }
    void block()
    {
        rate_hz = rate * rate_mul;
        depth_s.glide(glide_k()); fb_s.glide(glide_k());
    }
    void run(const float *x, float *y, int n)
    {
        for (int i = 0; i < n; i++) {
            float k = frac(i), v = x[i];
            ph += rate_hz / fs();
            if (ph >= 1.0f) ph -= 1.0f;
            float lfo = smooth(tri(ph));
            if (mode_idx == 2) {                                         /* Wobblee: three waves, none of them steady */
                ph2 += 0.37f * rate_hz / fs();
                if (ph2 >= 1.0f) ph2 -= 1.0f;
                ph3 += 2.3f * rate_hz / fs();
                if (ph3 >= 1.0f) ph3 -= 1.0f;
                lfo = 0.6f * lfo + 0.3f * smooth(tri(ph2)) + 0.1f * smooth(tri(ph3));
            }
            float ms = BASE_MS[mode_idx] + SWEEP_MS[mode_idx] * depth_s.at(k) * lfo;
            ms = ms < MIN_MS ? MIN_MS : ms;
            float wet = bbd2.tick(bbd1.tick(dl.tapf(msec(ms))));
            if (mode_idx == 2) wet = lofi.tick(wet);
            dl.in(v + fb_s.at(k) * wet);
            float fx = wet;
            if (filter_idx == 0) fx = (bp_hi.tick(wet) - bp_lo.tick(wet)) * BP_NORM;      /* BP */
            else if (filter_idx == 2) fx = hp_f.hp(wet);                                  /* HP */
            y[i] = is_vibee ? fx : DRY * (v + fx);
        }
    }
};
OS_EFFECT(SeabeeLite)
