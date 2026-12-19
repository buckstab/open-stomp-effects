/* JB Nano: a sustaining compressor with a switchable treble boost, after JangleBox's JB Nano (the small JangleBox:
 * Gain and Attack knobs and a footswitch for a preset treble boost). JangleBox publishes no schematic, so this is
 * built from what the pedal is documented to do, not from its components. Volts throughout (1.0 = 1 V). It follows
 * the structure of the SDK's example effects/ratt2.h (Open Stomp, GPL-3.0), and is cheap: one detector, one divide
 * and a soft ceiling per sample, and no oversampler (nothing here clips hard).
 *
 *   treble boost  the footswitch: a high shelf, +12 dB from a 1.5 kHz corner, ahead of the compressor, so the
 *                 boosted highs also drive it (they squash first, which is the "dynamic" in its boost)
 *   Gain          the drive into the compressor, 0 to +30 dB: the more of it, the harder the pedal clamps down
 *                 and the longer a note sustains
 *   compressor    a feed-forward sustainer: the output is the driven signal divided by 1 + level / THRESHOLD, with
 *                 the level taken from a peak detector. Quiet signals pass at 1:1; loud ones are pressed toward
 *                 THRESHOLD, whatever the input, so the ratio rises smoothly toward a limiter's and the knee is
 *                 soft (no logs needed: the detector is linear and the sustain comes out of the division)
 *   Attack        the detector's rise time, 1 ms to 40 ms (up is slower: the pick's snap gets through before the
 *                 compressor clamps). The release is fixed at 250 ms
 *   headroom      9 V: the stage swings about +-4 V before it flattens, softly (os::sat), which also tames the
 *                 transient a slow Attack lets through
 *
 * (the corner, the +12 dB, THRESHOLD, the release and the Attack range are this model's choices) */
#pragma once
#include "os/osfx.h"

struct JbNano : os::Effect<JbNano> {
    static constexpr os::Info info = os::Info{"JB Nano", os::Kind::Drive}.id("lib.jbnano").author("Open Stomp");
	static constexpr const char *ONOFF[2] = {"Off", "On"};
    os::Knob gain{"Gain", 0.0f, 1.0f, 0.5f};
    os::Knob attack{"Attack", 0.0f, 1.0f, 0.5f};
    os::Knob treble_boost{"Treble Boost", ONOFF, 2, 0};    /* below the middle: off; above: on (the footswitch) */

    static constexpr float GAIN_DB = 30.0f;                      /* Gain at full */
    static constexpr float TREBLE_HZ = 1500.0f;
    static constexpr float TREBLE_DB = 12.0f;
    static constexpr float THRESHOLD = 0.4f;                     /* volts: where the compressor settles loud notes */
    static constexpr float ATTACK_MIN_MS = 1.0f;
    static constexpr float ATTACK_MAX_MS = 40.0f;
    static constexpr float RELEASE_MS = 250.0f;
    static constexpr float CEILING = 4.0f;                       /* volts */

    os::LowPass1 high;                                           /* (its high part is the treble) */
    os::DcBlock dc;
    os::Smooth drive, treble_g;                                  /* (treble_g holds gain - 1) */
    float env = 0.0f;                                            /* the detector's level, volts */
    float attack_a = 0.01f, release_a = 0.0001f;                 /* per-sample coefficients, set below */

    void init(os::Host &)
    {
        high.set(TREBLE_HZ, fs());
        release_a = 1.0f / (1.0f + fs() * RELEASE_MS * 1e-3f);   /* (a one-pole's step: no exp needed) */
    }
    void reset()                                                 /* (switched on again) */
    {
        high.reset(); dc.reset(); drive.reset(); treble_g.reset();
        env = 0.0f;
    }
    void knobs_changed()
    {
        bool on = treble_boost.index();
        treble_g.to(on ? os::db_to_gain(TREBLE_DB) - 1.0f : 0.0f);
        drive.to(os::db_to_gain(os::lin(gain, 0.0f, GAIN_DB)));
        attack_a = 1.0f / (1.0f + fs() * os::lin(attack, ATTACK_MIN_MS, ATTACK_MAX_MS) * 1e-3f);
    }
    void block() { drive.glide(glide_k()); treble_g.glide(glide_k()); }
    void run(const float *x, float *y, int n)
    {
        for (int i = 0; i < n; i++) {
            float k = frac(i);
            float v = x[i];
            float d = (v + treble_g.at(k) * high.hp(v)) * drive.at(k);
            float r = d < 0.0f ? -d : d;
            env += (r > env ? attack_a : release_a) * (r - env);
            float g = 1.0f / (1.0f + env * (1.0f / THRESHOLD));
            y[i] = dc.tick(CEILING * os::sat(d * g * (1.0f / CEILING)));
        }
    }
};
OS_EFFECT(JbNano)
