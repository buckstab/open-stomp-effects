/* BigMuff: the sustaining fuzz of the 1970s (an Electro-Harmonix Big Muff Pi), built from its circuit: four
 * transistor stages and a passive tone control. Volts throughout (1.0 = 1 V). It follows the structure of the SDK's
 * example effects/ratt2.h (Open Stomp, GPL-3.0), and takes its IIR oversampler from it unchanged.
 *
 *   input booster  the first transistor stage: a clean gain of 10 (20 dB), softly limited at 3 V
 *   Sustain        a passive divider ahead of the clipping stages: from about 1/50 of the signal at zero (audio
 *                  taper) to all of it at full, so it sets how hard the stages are driven, not their gain
 *   clipping       two cascaded common-emitter stages, each with two 1N914 diodes in its feedback path: each is a
 *                  soft clipper that holds its output near +-0.6 V, and the two in a row make the hard clip. Gain 30
 *                  in the first, 15 in the second
 *   Tone           the passive control after them: a low-pass (39 k + 10 nF, 408 Hz) and a high-pass (22 k +
 *                  3.9 nF, 1.85 kHz), panned between by the knob. At noon both are partly open and the middle
 *                  falls out: a scoop of about -15 dB around 900 Hz; down it is dark, up it is thin and bright
 *   output         the last stage (an LPB-1-style booster) brings it back up; here, Volume, -20 to +10 dB
 *                  (not yet matched to bypass; see the README)
 *
 * The two clippers run at 4x, with the IIR half-band filters (below). The stage gains, the 0.6 V, the two
 * roll-offs (12 kHz in, 8 kHz out) and the divider's range are this model's choices; the tone corners are the usual
 * values for the American reissues. */
#pragma once
#include "os/osfx.h"

struct BigMuff : os::Effect<BigMuff> {
    static constexpr os::Info info = os::Info{"Big Muff", os::Kind::Drive}.id("lib.bigmuff").author("Open Stomp");
    os::Knob volume{"Volume", 0.0f, 1.0f, 0.3f};
	os::Knob sustain{"Sustain", 0.0f, 1.0f, 0.5f};
    os::Knob tone{"Tone", 0.0f, 1.0f, 0.45f};    

    static constexpr float BOOST = 10.0f;                        /* the input booster's gain */
    static constexpr float BOOST_CEILING = 3.0f;                 /* volts */
    static constexpr float DIVIDER_MIN = 0.02f;                  /* Sustain at zero */
    static constexpr float CLIP_V = 0.6f;                        /* volts: where the feedback diodes hold each stage */
    static constexpr float GAIN1 = 30.0f, GAIN2 = 15.0f;         /* the two clipping stages */
    static constexpr float IN_HZ = 12000.0f, OUT_HZ = 8000.0f;   /* the stages' Miller roll-offs, lumped */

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

    os::LowPass1 in_lp, out_lp, tone_lp, tone_hp;              /* (tone_hp: its high part is the high-pass) */
    Up4 up;
    os::DcBlock dc;
    os::Smooth divider, pan, out;

    static float stage(float v, float gain) { return CLIP_V * os::sat(v * gain * (1.0f / CLIP_V)); }

    void init(os::Host &)
    {
        in_lp.set(IN_HZ, fs());
        out_lp.set(OUT_HZ, fs());
        tone_lp.set(os::rc_hz(39e3f, 10e-9f), fs());           /* 408 Hz */
        tone_hp.set(os::rc_hz(22e3f, 3.9e-9f), fs());          /* 1.85 kHz */
    }
    void reset()                                               /* (switched on again) */
    {
        in_lp.reset(); out_lp.reset(); tone_lp.reset(); tone_hp.reset(); dc.reset();
        up.reset(); divider.reset(); pan.reset(); out.reset();
    }
    void knobs_changed()
    {
        divider.to(DIVIDER_MIN + (1.0f - DIVIDER_MIN) * os::taper_audio(sustain));
        pan.to(os::lin(tone, 0.0f, 1.0f));
        out.to(os::db_to_gain(os::lin(volume, -20.0f, 10.0f)));
    }
    void block() { divider.glide(glide_k()); pan.glide(glide_k()); out.glide(glide_k()); }
    void run(const float *x, float *y, int n)
    {
        float w[os::MAX_BLOCK];
        for (int i = 0; i < n; i++) {                            /* input booster, then the Sustain divider */
            float v = BOOST_CEILING * os::sat(x[i] * BOOST * (1.0f / BOOST_CEILING));
            w[i] = in_lp.tick(v) * divider.at(frac(i));
        }
        up.run(w, n, [](float v) { return stage(stage(v, GAIN1), GAIN2); });
        for (int i = 0; i < n; i++) {                            /* tone control, then the output */
            float k = frac(i);
            float v = out_lp.tick(dc.tick(w[i]));
            float t = pan.at(k);
            y[i] = ((1.0f - t) * tone_lp.tick(v) + t * tone_hp.hp(v)) * out.at(k);
        }
    }
};
OS_EFFECT(BigMuff)
