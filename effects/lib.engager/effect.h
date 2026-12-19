/* Engager: a clean boost with a three-band EQ, after Fender's Engager Boost. Fender's is an all-original circuit with
 * no published schematic, so this is built from what the pedal is documented to do (up to 20 dB of boost, Bass,
 * Middle and Treble, a switch for where the Middle sits), not from its components. Volts throughout (1.0 = 1 V).
 * It follows the structure of the SDK's example effects/ratt2.h (Open Stomp, GPL-3.0), and is far cheaper: nothing
 * here clips hard, so there is no oversampler, only a soft ceiling where the op-amp would run out of supply.
 *
 *   EQ           three parallel first-order sections that add to the dry signal, so with every knob at noon the
 *                path is exactly flat and the EQ can be ignored:
 *                  Bass    low shelf, 120 Hz corner, +-12 dB
 *                  Middle  a broad band, +-12 dB, centred on 500 Hz or 1.5 kHz (the Mid Freq switch)
 *                  Treble  high shelf, 3 kHz corner, +-12 dB
 *                (the +-12 dB range, the corners and the two centres are this model's choices)
 *   Level        0 to +20 dB, after the EQ. At 0 dB with the EQ flat the block is a straight wire
 *   headroom     9 V battery: the stage swings about +-4 V before it flattens, and does so softly (os::sat), so
 *                a hot signal fattens up instead of breaking
 *
 * The band is the difference of two one-pole low-passes (a wide band-pass); its peak is 0.72 of the shared
 * level, so it is scaled up by MID_NORM to make the Middle knob mean what it says. */
#pragma once
#include "os/osfx.h"

struct Engager : os::Effect<Engager> {
    static constexpr os::Info info = os::Info{"Engager Boost", os::Kind::Drive}.id("lib.engager").author("Open Stomp");
    os::Knob level{"Level", 0.0f, 1.0f, 0.5f};
    os::Knob bass{"Bass", 0.0f, 1.0f, 0.5f};
    os::Knob middle{"Middle", 0.0f, 1.0f, 0.5f};
    os::Knob treble{"Treble", 0.0f, 1.0f, 0.5f};
    os::Knob mid_freq{"Mid Freq", 0.0f, 1.0f, 0.0f};            /* below the middle: low mids; above: high mids */

    static constexpr float BOOST_DB = 20.0f;                     /* Level at full */
    static constexpr float EQ_DB = 12.0f;                        /* each EQ knob, either way */
    static constexpr float BASS_HZ = 120.0f;
    static constexpr float TREBLE_HZ = 3000.0f;
    /* the band's two low-pass corners for the low and the high Middle: a factor of about 6.3 apart (2.6 octaves),
     * so centred on their geometric means, 500 Hz and 1.5 kHz */
    static constexpr float MID_LO[2] = {200.0f, 600.0f};
    static constexpr float MID_HI[2] = {1250.0f, 3800.0f};
    static constexpr float MID_NORM = 1.38f;                     /* 1 / 0.72, the band's peak */
    static constexpr float CEILING = 4.0f;                       /* volts */

    os::LowPass1 low, mid_lo, mid_hi, high;                      /* (high: its high part is the treble) */
    os::DcBlock dc;
    os::Smooth bass_g, mid_g, treble_g, out;                     /* (the three EQ ones hold gain - 1) */

    void init(os::Host &)
    {
        low.set(BASS_HZ, fs());
        high.set(TREBLE_HZ, fs());
    }
    void reset()                                                 /* (switched on again) */
    {
        low.reset(); mid_lo.reset(); mid_hi.reset(); high.reset(); dc.reset();
        bass_g.reset(); mid_g.reset(); treble_g.reset(); out.reset();
    }
    void knobs_changed()
    {
        int hi = os::lin(mid_freq, 0.0f, 1.0f) > 0.5f ? 1 : 0;
        mid_lo.set(os::clamp(MID_LO[hi], 20.0f, 0.45f * fs()), fs());
        mid_hi.set(os::clamp(MID_HI[hi], 20.0f, 0.45f * fs()), fs());
        bass_g.to(os::db_to_gain(os::lin(bass, -EQ_DB, EQ_DB)) - 1.0f);
        mid_g.to(MID_NORM * (os::db_to_gain(os::lin(middle, -EQ_DB, EQ_DB)) - 1.0f));
        treble_g.to(os::db_to_gain(os::lin(treble, -EQ_DB, EQ_DB)) - 1.0f);
        out.to(os::db_to_gain(os::lin(level, 0.0f, BOOST_DB)));
    }
    void block() { bass_g.glide(glide_k()); mid_g.glide(glide_k()); treble_g.glide(glide_k()); out.glide(glide_k()); }
    void run(const float *x, float *y, int n)
    {
        for (int i = 0; i < n; i++) {
            float v = x[i];
            float k = frac(i);
            float lows = low.tick(v);
            float band = mid_hi.tick(v) - mid_lo.tick(v);
            float highs = high.hp(v);
            float s = v + bass_g.at(k) * lows + mid_g.at(k) * band + treble_g.at(k) * highs;
            y[i] = dc.tick(CEILING * os::sat(s * out.at(k) * (1.0f / CEILING)));
        }
    }
};
OS_EFFECT(Engager)
