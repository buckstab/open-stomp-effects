/* MT2: a very high-gain metal distortion after the famous black-and-grey pedal: a mid-peaking op-amp stage that
 * already clips, a second gain stage into hard silicon diodes, then a "smile" of post-distortion filters and an
 * active three-band EQ whose mid band sweeps. Tight, saturated, with endless sustain. Volts throughout
 * (1.0 = 1 V). Values follow the published Electric Druid analysis of the MT-2 unless marked "estimate".
 *
 *   input        a high-pass at 106 Hz (keeps the lows from flubbing at this much gain)
 *   stage 1      a fixed gain stage whose feedback has a resonant (gyrator) leg: +36 dB at 960 Hz (Q 1.66), unity
 *                elsewhere, closed at the top by 220k / 100 pF (7.2 kHz). It is not a mild boost: on 9 V it hits its
 *                own rails (about +-4 V, an estimate), so it is already clipping, hardest around 1 kHz
 *   between      a 10k / 10k divider (half) with a 340 Hz low-pass, then a 48 Hz high-pass into stage 2: this is
 *                what rounds the rail-clipped signal off before it goes on
 *   stage 2      the Dist pot only: gain 1 + (1 k + 250 k pot) / 1 k, that is 2x to 252x (6 to 48 dB), its top
 *                closing with the gain (47 pF: 13.5 kHz at the top of Dist), then its own rails
 *   clipping     silicon diodes to ground behind 2.2 k (solved exactly: os::DiodeClipper)
 *   after        a soft low-pass after the diodes (-10 dB at most), then two resonances: 105 Hz and 4.9 kHz, which
 *                with the mids that stay put make the "smile"; then the EQ: Low, a broad bell at 105 Hz; High, a
 *                shelf near 6 kHz; Mid, a peak (Q 1) at Mid Freq, 200 Hz to 5 kHz: each -15 to +15 dB
 *   Level        compensated so that noon matches bypass at any Dist (LOUDNESS, with the EQ flat), -15 to +15 dB
 *                around that
 *
 * Both stages' clipping and the diodes run at 4x. */
#pragma once
#include "os/osfx.h"

struct Mt2 : os::Effect<Mt2> {
    static constexpr os::Info info = os::Info{"MT2", os::Kind::Drive}.id("lib.mt2").author("Open Stomp");
    os::Knob level{"Level", 0.0f, 1.0f, 0.4f};
    os::Knob dist{"Dist", 0.0f, 1.0f, 0.6f};
    os::Knob low{"Low", -15.0f, 15.0f, 0.0f, os::Unit::dB};
    os::Knob high{"High", -15.0f, 15.0f, 0.0f, os::Unit::dB};
    os::Knob mid{"Mid", -15.0f, 15.0f, 0.0f, os::Unit::dB};
    os::Knob mid_freq{"Mid Freq", 200.0f, 5000.0f, 800.0f, os::Unit::Hz, os::Taper::Log};

    /* dB to add at Dist 0, 1/4, 1/2, 3/4, 1 for Level at noon (EQ flat) to match bypass.
     * PROVISIONAL: worked out on a synthetic plucked-string signal (broadband RMS, about 50 mV rms) against stand-in
     * versions of the os:: blocks, after the circuit changes above. Re-measure them on the test recording. */
    static constexpr float LOUDNESS[5] = {-14.25f, -18.83f, -21.34f, -22.10f, -22.37f};

    static constexpr float RAIL = 4.0f;                        /* the op-amps' swing in volts on 9 V (estimate) */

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

    /* Stage 1's resonant leg: a zero-delay-feedback state-variable filter, bandpass of unity gain at its centre
     * (fc, Q as the -3 dB width of the peak). Stage gain = 1 + 62 x this: 1x away from fc, 63x (36 dB) at fc. */
    struct Resonance {
        float g = 0.0f, k = 1.0f, a1 = 1.0f, s1 = 0.0f, s2 = 0.0f;
        void set(float fc, float q, float fs)
        {
            float x = 3.14159265f * fc / fs;
            if (x > 0.78f) x = 0.78f;
            const float x2 = x * x;                            /* tan by a Pade [5/4], accurate for x < 0.8 */
            g = x * (945.0f - 105.0f * x2 + x2 * x2) / (945.0f - 420.0f * x2 + 15.0f * x2 * x2);
            k = 1.0f / q;
            a1 = 1.0f / (1.0f + g * (g + k));
        }
        float tick(float x)
        {
            const float hp = (x - (g + k) * s1 - s2) * a1;
            const float bp = g * hp + s1;
            s1 = g * hp + bp;
            const float lp = g * bp + s2;
            s2 = g * bp + lp;
            return k * bp;
        }
        void reset() { s1 = s2 = 0.0f; }
    };

    os::HighPass1 input;
    os::LowPass1 top1;                                         /* stage 1's 220k / 100 pF */
    Resonance gyro1;
    os::LowPass1 between;                                      /* (at 4x) */
    os::HighPass1 couple2;                                     /* (at 4x) */
    os::LowPass1 top2;                                         /* stage 2's 47 pF (at 4x) */
    os::Biquad shelfLp, gyroLo, gyroHi, lows, highs, mids;
    Up4 up;
    os::DiodeClipper diodes;
    os::DcBlock dc;
    os::Smooth gain2, out;

    void init(os::Host &)
    {
        input.set(106.0f, fs());
        top1.set(7200.0f, fs());
        gyro1.set(960.0f, 1.66f, fs());
        between.set(340.0f, 4.0f * fs());
        couple2.set(48.0f, 4.0f * fs());
        shelfLp.high_shelf(2200.0f, -10.0f, fs());
        gyroLo.peak(105.0f, 1.2f, 8.0f, fs());
        gyroHi.peak(4900.0f, 2.2f, 8.0f, fs());
        diodes.set(2.2e3f, os::diode::Si, 4.25f);
    }
    void reset()                                               /* (switched on again: all but the diode table) */
    {
        input.reset(); top1.reset(); gyro1.reset(); between.reset(); couple2.reset(); top2.reset();
        shelfLp.reset(); gyroLo.reset(); gyroHi.reset(); lows.reset(); highs.reset(); mids.reset();
        up.reset(); dc.reset(); gain2.reset(); out.reset();
    }
    void knobs_changed()
    {
        /* The Dist pot (250k, audio taper: about 15 % of it at noon) is in series with 1 k in the feedback of
         * stage 2, and 1 k to ground below: gain 1 + Rf / 1 k. */
        const float t = dist * dist * (0.2f + 0.8f * dist);
        const float rf = 1000.0f + 250000.0f * t;
        gain2.to(1.0f + rf * 1e-3f);
        float fc = 3.386e9f / rf;                              /* 1 / (2 pi Rf 47 pF) */
        if (fc > 40000.0f) fc = 40000.0f;
        top2.set(fc, 4.0f * fs());
        lows.peak(105.0f, 0.7f, low, fs());
        highs.high_shelf(6000.0f, high, fs());
        mids.peak(mid_freq, 1.0f, mid, fs());
        out.to(os::db_to_gain(os::lin(level, -15.0f, 15.0f) + os::table(LOUDNESS, dist)));
    }
    void block() { gain2.glide(glide_k()); out.glide(glide_k()); }
    void run(const float *x, float *y, int n)
    {
        float w[os::MAX_BLOCK];
        for (int i = 0; i < n; i++) {
            float v = input.tick(x[i]);
            w[i] = top1.tick(v + 62.0f * gyro1.tick(v));       /* stage 1: +36 dB at 960 Hz */
        }
        const os::DiodeClipper &d = diodes;
        os::LowPass1 &b = between;
        os::HighPass1 &h = couple2;
        os::LowPass1 &l = top2;
        float g2 = gain2.prev;                                 /* (ramped across the 4n samples) */
        const float dg = (gain2.cur - gain2.prev) / (float)(4 * n);
        up.run(w, n, [&d, &b, &h, &l, &g2, dg](float v) {
            g2 += dg;
            float a = RAIL * os::knee_clip(v * (1.0f / RAIL), 0.9f);        /* stage 1 against its rails */
            a = h.tick(0.5f * b.tick(a));                                    /* divider, 340 Hz, 48 Hz */
            a = RAIL * os::knee_clip(g2 * l.tick(a) * (1.0f / RAIL), 0.9f);  /* stage 2 against its rails */
            return d.tick(a);                                                /* the diodes */
        });
        for (int i = 0; i < n; i++) {
            float v = gyroHi.tick(gyroLo.tick(shelfLp.tick(dc.tick(w[i]))));
            y[i] = mids.tick(highs.tick(lows.tick(v))) * out.at(frac(i));
        }
    }
};
OS_EFFECT(Mt2)
