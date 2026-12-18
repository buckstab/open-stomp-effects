/* Klone: a transparent overdrive after the most famous boutique pedal of the 1990s: an op-amp drive into germanium
 * diodes, summed with a clean copy of the guitar. Volts throughout (1.0 = 1 V). Values follow the published
 * ElectroSmash analysis of the Klon Centaur unless marked "estimate".
 *
 *   clean paths  the two feed-forward networks, which bypass the drive. Network 1 is a fixed low-pass at 106 Hz that
 *                adds low end; network 2 is the second gang of the dual Gain pot: full level at the bottom of Gain,
 *                about 0.4 at the top, so the clean guitar keeps the pick attack whatever the gain
 *   drive path   a high-pass at 500 Hz that keeps a quarter of the lows, then the first gang: an op-amp gain stage,
 *                0 to 40 dB (the peak around 1 kHz), whose feedback cap closes the top (9 kHz at the bottom of Gain,
 *                4 kHz at the top). It runs on the plain 9 V supply, so it swings only about +-3.5 V (estimate) and
 *                at high Gain it hits its own rails before the diodes do
 *   clipping     germanium diodes (1N34A, 0.35 V) to ground behind 1.5 k (solved exactly: os::DiodeClipper): hard
 *                clipping with a soft knee, at about 0.3 V
 *   summing      the three paths added: clean + 0.3 x network 1 + 2 x clipped (the weights are an estimate). The
 *                summing op-amp runs on 18 V / -9 V, so it never clips, and its feedback cap is a low-pass at 495 Hz
 *                that leans the whole sum into the mid hump
 *   Treble       the active treble control: a high shelf from 408 Hz. The ends of the pot give -8 and +18.2 dB
 *                (the circuit's own gains); the positions between follow the pot's divider, with the pot taken
 *                as linear (estimate), so noon is +3 dB and flat is at about a third
 *   Output       compensated so that noon matches bypass at any Gain (LOUDNESS), -15 to +15 dB around that; up from
 *                there it is the big clean boost the original is loved for
 *
 * The drive path's op-amp limit and diodes run at 4x; the clean paths are delayed to line up with them. */
#pragma once
#include "os/osfx.h"

struct Klone : os::Effect<Klone> {
    static constexpr os::Info info = os::Info{"Klone", os::Kind::Drive}.id("lib.klone").author("Open Stomp");
    os::Knob gain{"Gain", 0.0f, 1.0f, 0.3f};
    os::Knob treble{"Treble", 0.0f, 1.0f, 0.5f};
    os::Knob output{"Output", 0.0f, 1.0f, 0.5f};

    /* dB to add at Gain 0, 1/4, 1/2, 3/4, 1 for Output at noon (Treble at noon) to match bypass.
     * PROVISIONAL: worked out on a synthetic plucked-string signal (broadband RMS, about 80 mV rms) against stand-in
     * versions of the os:: blocks, after the circuit changes above. Re-measure them on the test recording. */
    static constexpr float LOUDNESS[5] = {-4.79f, -9.22f, -13.72f, -16.94f, -18.95f};

    /* dB of the Treble shelf at Treble 0, 1/4, 1/2, 3/4, 1: (10k x + 4.7k) / (1.8k + 10k (1 - x)) from the circuit */
    static constexpr float TREBLE_DB[5] = {-8.00f, -2.22f, 3.09f, 9.06f, 18.24f};

    static constexpr float RAIL = 3.5f;                        /* the gain stage's swing in volts (estimate) */
    static constexpr float LOWS = 0.3f;                        /* network 1's weight in the sum (estimate) */

    /* 4x oversampling around the clipping: two polyphase IIR half-band stages, each two chains of first-order
     * all-passes (Valenzuela and Constantinides' design, the formulas as in Laurent de Soras' HIIR; coefficients
     * worked out offline). 48 -> 96 kHz: flat to 20 kHz, -88 dB from 28 kHz; 96 -> 192 kHz: -85 dB from 76 kHz.
     * About a third of os::Oversample4's cost; its phase bends near 20 kHz, which a drive doesn't mind. */
    struct Up4 {
        template <int N> struct Chain {
            float x1[N] = {}, y1[N] = {};
            float tick(const float (&a)[N], float x)
            {
                for (int i = 0; i < N; i++) { float y = a[i] * (x - y1[i]) + x1[i]; x1[i] = x; y1[i] = y; x = y; }
                return x;
            }
        };
        static constexpr float A1[4] = {0.0506389195f, 0.3589579757f, 0.6914925242f, 0.9414809388f};
        static constexpr float B1[3] = {0.1842043130f, 0.5353462365f, 0.8238403803f};
        static constexpr float A2[2] = {0.0606901310f, 0.4743376600f};
        static constexpr float B2[2] = {0.2280113759f, 0.7955654776f};
        Chain<4> ua1, da1;
        Chain<3> ub1, db1;
        Chain<2> ua2, ub2, da2, db2;
        void reset() { *this = Up4(); }
        template <class F> void run(float *w, int n, F f)
        {
            for (int i = 0; i < n; i++) {
                float e = ua1.tick(A1, w[i]), o = ub1.tick(B1, w[i]);             /* 96 kHz */
                float s0 = f(ua2.tick(A2, e)), s1 = f(ub2.tick(B2, e));            /* 192 kHz, shaped */
                float s2 = f(ua2.tick(A2, o)), s3 = f(ub2.tick(B2, o));
                float d0 = 0.5f * (da2.tick(A2, s1) + db2.tick(B2, s0));           /* back to 96 kHz */
                float d1 = 0.5f * (da2.tick(A2, s3) + db2.tick(B2, s2));
                w[i] = 0.5f * (da1.tick(A1, d1) + db1.tick(B1, d0));               /* and 48 kHz */
            }
        }
    };

    /* The clean part's delay, lining it up with what went through Up4 (3.64 samples there, flat within 0.2 to
     * 8 kHz, measured): two samples and a first-order all-pass of 1.64 (Thiran). */
    struct Align {
        float d0 = 0.0f, d1 = 0.0f, z = 0.0f;
        static constexpr float A = -0.2481f;                  /* (1 - 1.64) / (1 + 1.64), rounded to the fit */
        void reset() { d0 = d1 = z = 0.0f; }
        float tick(float x)
        {
            float v = d1, y = A * v + z;
            z = v - A * y;
            d1 = d0; d0 = x;
            return y;
        }
    };

    os::LowPass1 thin, low, opamp, top;
    Up4 up;
    Align align;
    os::DiodeClipper diodes;
    os::DcBlock dc;
    os::Biquad shelf;
    os::Smooth drive, clean, out;

    void init(os::Host &)
    {
        thin.set(500.0f, fs());
        low.set(106.0f, fs());                                 /* feed-forward network 1 */
        top.set(495.0f, fs());                                 /* the summing op-amp's feedback cap */
        diodes.set(1.5e3f, os::diode::Ge, 9.0f);
    }
    void reset()                                               /* (switched on again: all but the diode table) */
    {
        thin.reset(); low.reset(); opamp.reset(); top.reset(); up.reset(); align.reset(); dc.reset(); shelf.reset();
        drive.reset(); clean.reset(); out.reset();
    }
    void knobs_changed()
    {
        drive.to(os::db_to_gain(40.0f * gain));
        clean.to(os::lin(gain, 1.0f, 0.4f));
        opamp.set(os::exp_map(gain, 9000.0f, 4000.0f), fs());
        shelf.high_shelf(408.0f, os::table(TREBLE_DB, treble), fs());
        out.to(os::db_to_gain(os::lin(output, -15.0f, 15.0f) + os::table(LOUDNESS, gain)));
    }
    void block() { drive.glide(glide_k()); clean.glide(glide_k()); out.glide(glide_k()); }
    void run(const float *x, float *y, int n)
    {
        float w[os::MAX_BLOCK];
        for (int i = 0; i < n; i++) {
            float v = x[i] - 0.75f * thin.tick(x[i]);          /* keeps a quarter of the lows */
            w[i] = opamp.tick(v * drive.at(frac(i)));
        }
        const os::DiodeClipper &d = diodes;
        up.run(w, n, [&d](float v) { return d.tick(RAIL * os::knee_clip(v * (1.0f / RAIL), 0.9f)); });
        for (int i = 0; i < n; i++) {
            float f = frac(i);
            float c = align.tick(x[i]);
            float sum = c * clean.at(f) + LOWS * low.tick(c) + 2.0f * dc.tick(w[i]);
            y[i] = shelf.tick(top.tick(sum)) * out.at(f);
        }
    }
};
OS_EFFECT(Klone)
