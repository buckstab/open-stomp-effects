/* BluesDriver: the amp-like overdrive of the 1990s (a Boss BD-2), built from what is published of its circuit.
 * Volts throughout (1.0 = 1 V). It follows the structure of the SDK's example effects/ratt2.h (Open Stomp,
 * GPL-3.0), and takes its IIR oversampler from it unchanged.
 *
 *   gain stages   two transistor stages in a row, each clipping on its own (the "multi-stage clipping" that makes
 *                 it sag and clean up like an amp), one dual-gang 250 k pot setting the feedback resistance Rg of
 *                 both. Each stage's gain is 1 + Rg x (the current in its RC legs to ground), so it rises with
 *                 frequency:
 *                   stage 1  two legs: from 700 Hz (47 k) and from 72 Hz (22 k), the second the bass gain that
 *                            makes the first stage fatter and fuzzier when turned up
 *                   stage 2  one leg, from 700 Hz (33 k)
 *                 about 44 dB at the top at full Gain (less for the lows), and unity at zero
 *   clipping      each stage a soft, slightly asymmetric ceiling (os::sat, off-centre): +-3 V after the first,
 *                 +-4 V after the second, with the coupling DC taken out between them. (The op-amp stage's two
 *                 diodes after them only guard it, so they are left out)
 *   Tone          the Fender-style control after the clipping: down it is a low-pass (900 Hz), up it is a
 *                 bright high-pass lift (+6 dB from 1.8 kHz), so the lows stay full at either end
 *   Level         the output, -15 to +15 dB (not yet matched to bypass; see the README)
 *   bass boost    last, the +6 dB at 120 Hz of the op-amp stage with its simulated inductor, as a low shelf
 *
 * Both clippers run at 4x, with the IIR half-band filters (below). Only the corners (700 Hz, 72 Hz, 120 Hz and the
 * +6 dB) come from the published circuit; the leg resistors, the ceilings, the asymmetry and the Tone's two
 * ends are this model's choices. */
#pragma once
#include "os/osfx.h"

struct BluesDriver : os::Effect<BluesDriver> {
    static constexpr os::Info info = os::Info{"Blues Driver", os::Kind::Drive}.id("lib.bbd2").author("Open Stomp");
    os::Knob gain{"Gain", 0.0f, 1.0f, 0.5f};
    os::Knob tone{"Tone", 0.0f, 1.0f, 0.5f};
    os::Knob level{"Level", 0.0f, 1.0f, 0.5f};

    static constexpr float RG_MAX = 250e3f;                      /* the gain pot, ohms */
    static constexpr float R1A = 47e3f, R1B = 22e3f, R2A = 33e3f;   /* the legs' resistances, ohms */
    static constexpr float HZ_700 = 700.0f, HZ_72 = 72.0f;
    static constexpr float CLIP1 = 3.0f, CLIP2 = 4.0f;           /* volts */
    static constexpr float BIAS = 0.15f;                         /* the ceiling's offset, as a fraction of it */
    static constexpr float DARK_HZ = 900.0f, BRIGHT_HZ = 1800.0f;
    static constexpr float BASS_HZ = 120.0f;                     /* the +6 dB shelf's corner */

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

    os::LowPass1 s1a, s1b, s2a;                                  /* (the legs: their high parts are the currents) */
    os::LowPass1 dark, bright, bass_shelf;                       /* (bright: its high part is used) */
    Up4 up1, up2;
    os::DcBlock dc1, dc2;
    os::Smooth rg, tone_t, out;
    float bias_sat = 0.0f;                                       /* os::sat(BIAS): the ceiling's resting point */

    static float ceiling(float v, float c, float off) { return c * (os::sat(v * (1.0f / c) + BIAS) - off); }

    void init(os::Host &)
    {
        s1a.set(HZ_700, fs());
        s1b.set(HZ_72, fs());
        s2a.set(HZ_700, fs());
        dark.set(DARK_HZ, fs());
        bright.set(BRIGHT_HZ, fs());
        bass_shelf.set(BASS_HZ, fs());
        bias_sat = os::sat(BIAS);
    }
    void reset()                                                 /* (switched on again) */
    {
        s1a.reset(); s1b.reset(); s2a.reset(); dark.reset(); bright.reset(); bass_shelf.reset();
        up1.reset(); up2.reset(); dc1.reset(); dc2.reset();
        rg.reset(); tone_t.reset(); out.reset();
    }
    void knobs_changed()
    {
        rg.to(RG_MAX * os::taper_audio(gain));                   /* (both stages: a dual-gang pot) */
        tone_t.to(os::lin(tone, 0.0f, 1.0f));
        out.to(os::db_to_gain(os::lin(level, -15.0f, 15.0f)));
    }
    void block() { rg.glide(glide_k()); tone_t.glide(glide_k()); out.glide(glide_k()); }
    void run(const float *x, float *y, int n)
    {
        float w[os::MAX_BLOCK];
        const float off = bias_sat;
        for (int i = 0; i < n; i++) {                            /* stage 1 */
            float v = x[i];
            float current = s1a.hp(v) * (1.0f / R1A) + s1b.hp(v) * (1.0f / R1B);
            w[i] = v + rg.at(frac(i)) * current;
        }
        up1.run(w, n, [off](float v) { return ceiling(v, CLIP1, off); });
        for (int i = 0; i < n; i++) {                            /* stage 2 */
            float v = dc1.tick(w[i]);
            w[i] = v + rg.at(frac(i)) * (s2a.hp(v) * (1.0f / R2A));
        }
        up2.run(w, n, [off](float v) { return ceiling(v, CLIP2, off); });
        for (int i = 0; i < n; i++) {
            float k = frac(i);
            float v = dc2.tick(w[i]);
            float t = tone_t.at(k);
            float lift = v + bright.hp(v);                       /* up: +6 dB of highs */
            float s = (1.0f - t) * dark.tick(v) + t * lift;      /* down: low-pass */
            s *= out.at(k);
            y[i] = s + bass_shelf.tick(s);                       /* +6 dB below 120 Hz */
        }
    }
};
OS_EFFECT(BluesDriver)
