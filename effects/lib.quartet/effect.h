/* Quartet: four pedals in one: a clean booster, an overdrive, a distortion and a fuzz, behind one set of knobs. An
 * original design, not a copy of any pedal. Volts throughout (1.0 = 1 V). It follows the structure of the SDK's
 * example effects/ratt2.h (Open Stomp, GPL-3.0), and takes its IIR oversampler from it unchanged: the whole signal
 * passes through, mono.
 *
 * Seven knobs, the build script's limit: Mode, Gain, Tone, Level, Bass, Character and Mix.
 *
 *   Mode       Boost, Overdrive, Distortion or Fuzz. Each is a gain range, a voicing ahead of the shaper, a shaper
 *              (the clipping, run at 4x) and a trim that keeps the four near each other in loudness:
 *     Boost       a clean booster: gain 0 to +20 dB into a soft ceiling at +-4 V (os::sat), so a hot signal only
 *                 fattens up. Nothing ahead of it but a slight low cut
 *     Overdrive   gain +6 to +36 dB; a low cut at 120 Hz, then a lopsided soft clip (+-1.2 V, off-centre like a tube
 *                 stage), which can be made harder (see Character)
 *     Distortion  gain +12 to +54 dB; then 1 k into two silicon diodes (os::DiodeClipper), hard at about 0.6 V
 *     Fuzz        gain +20 to +60 dB; two lopsided clippers in a row (+-1.0 V, then +-0.6 V after 12 dB more gain): a
 *                 squared, spitting, compressed fuzz
 *   Gain       the gain within the Mode's range, in dB (linear in dB)
 *   Character  one control that does the job each Mode needs:
 *                 Boost       Push: from flat to a mid-forward lift of +6 dB at 1.2 kHz, to cut through
 *                 Overdrive   Bite: from the soft clip to the hard one (a clamp at +-0.7 V blended in)
 *                 Distortion  Tight: the low cut ahead of the clipping, 60 Hz (full) up to 390 Hz (tight and chunky)
 *                 Fuzz        Bias: from an even clip to a heavily lopsided one, 5 % to 95 % offset, brighter with even
 *                             harmonics
 *   Tone       a two-pole low-pass after the clipping, 1.2 kHz (dark) to 12 kHz (open)
 *   Bass       a low shelf at 100 Hz, -9 to +9 dB, after it
 *   Level      the output, -15 to +15 dB (on top of each Mode's trim)
 *   Mix        the wet signal against the dry: at full it is all wet. The dry signal is not delayed to match the
 *              oversampler, so a Mix in the middle has a little comb filtering
 *
 * The ranges, ceilings, corners and trims are this model's choices; none is measured. */
#pragma once
#include "os/osfx.h"

struct Quartet : os::Effect<Quartet> {
    static constexpr os::Info info = os::Info{"Quartet", os::Kind::Drive}.id("lib.quartet").author("Open Stomp");
    static constexpr const char *MODES[4] = {"Boost", "Overdrive", "Distortion", "Fuzz"};
    os::Knob mode{"Mode", MODES, 4, 1};
    os::Knob gain{"Gain", 0.0f, 1.0f, 0.5f};
    os::Knob tone{"Tone", 0.0f, 1.0f, 0.5f};
    os::Knob level{"Level", 0.0f, 1.0f, 0.5f};
    os::Knob bass{"Bass", 0.0f, 1.0f, 0.5f};
    os::Knob character{"Character", 0.0f, 1.0f, 0.5f};
    os::Knob mix{"Mix", 0.0f, 1.0f, 1.0f, os::Unit::Percent};

    static constexpr float GAIN_LO_DB[4] = {0.0f, 6.0f, 12.0f, 20.0f}, GAIN_HI_DB[4] = {20.0f, 36.0f, 54.0f, 60.0f};
    static constexpr float LOWCUT_HZ[4] = {20.0f, 120.0f, 60.0f, 80.0f};   /* Distortion's moves with Character */
    static constexpr float TRIM_DB[4] = {0.0f, -6.0f, 0.0f, -3.0f};
    static constexpr float BOOST_V = 4.0f;                                /* Boost's ceiling */
    static constexpr float OD_V = 1.2f, OD_BIAS = 0.2f, OD_HARD_V = 0.7f; /* Overdrive's soft ceiling, its offset, its hard clamp */
    static constexpr float FZ1_V = 1.0f, FZ2_V = 0.6f, FZ_STAGE = 4.0f;   /* Fuzz's two ceilings, the gain between */
    static constexpr float MID_LO_HZ = 500.0f, MID_HI_HZ = 2900.0f, MID_NORM = 1.42f;   /* Push's band, about 1.2 kHz */
    static constexpr float PUSH = 1.0f;                                   /* Push at full: +6 dB (gain - 1) */
    static constexpr float TONE_LO_HZ = 1200.0f, TONE_OCT = 3.3f;         /* 1.2 kHz .. 12 kHz */
    static constexpr float BASS_HZ = 100.0f, BASS_DB = 9.0f;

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

    os::LowPass1 pre_hp, mid_lo, mid_hi, tone1, tone2, bass_f;           /* (pre_hp: its high part is used) */
    Up4 up;
    os::DiodeClipper diodes;
    os::DcBlock dc;
    os::Smooth gain_s, push_g, bass_g, out, mix_s;                       /* (push_g, bass_g hold gain - 1) */
    int mode_idx = 1;
    float hard = 0.0f, bias = 0.0f, bias_sat = 0.0f;                     /* Overdrive's Bite; Fuzz's offset and its os::sat */
    float od_off = 0.0f;                                                 /* os::sat(OD_BIAS) */

    static float lopsided(float v, float c, float b, float off) { return c * (os::sat(v * (1.0f / c) + b) - off); }

    void init(os::Host &)
    {
        mid_lo.set(MID_LO_HZ, fs());
        mid_hi.set(MID_HI_HZ, fs());
        bass_f.set(BASS_HZ, fs());
        diodes.set(1000.0f, os::diode::Si, 4.0f);              /* (the stage never swings past 4 V) */
        od_off = os::sat(OD_BIAS);
    }
    void reset()                                               /* (switched on again: all but the diode table) */
    {
        pre_hp.reset(); mid_lo.reset(); mid_hi.reset(); tone1.reset(); tone2.reset(); bass_f.reset();
        up.reset(); dc.reset();
        gain_s.reset(); push_g.reset(); bass_g.reset(); out.reset(); mix_s.reset();
    }
    void knobs_changed()
    {
        int m = mode_idx = mode.index();
        float ch = os::lin(character, 0.0f, 1.0f);
        gain_s.to(os::db_to_gain(os::lin(gain, GAIN_LO_DB[m], GAIN_HI_DB[m])));
        float lowcut = m == 2 ? 60.0f * os::exp2(2.7f * ch) : LOWCUT_HZ[m];   /* Distortion: Tight */
        pre_hp.set(os::clamp(lowcut, 10.0f, 0.45f * fs()), fs());
        push_g.to(m == 0 ? MID_NORM * PUSH * ch : 0.0f);                       /* Boost: Push */
        hard = m == 1 ? ch : 0.0f;                                             /* Overdrive: Bite */
        bias = 0.05f + 0.9f * ch;                                              /* Fuzz: Bias */
        bias_sat = os::sat(bias);
        float hz = os::clamp(TONE_LO_HZ * os::exp2(TONE_OCT * os::lin(tone, 0.0f, 1.0f)), 20.0f, 0.45f * fs());
        tone1.set(hz, fs());
        tone2.set(hz, fs());
        bass_g.to(os::db_to_gain(os::lin(bass, -BASS_DB, BASS_DB)) - 1.0f);
        out.to(os::db_to_gain(os::lin(level, -15.0f, 15.0f) + TRIM_DB[m]));
        mix_s.to(os::lin(mix, 0.0f, 1.0f));
    }
    void block()
    {
        gain_s.glide(glide_k()); push_g.glide(glide_k()); bass_g.glide(glide_k()); out.glide(glide_k());
        mix_s.glide(glide_k());
    }
    void run(const float *x, float *y, int n)
    {
        float w[os::MAX_BLOCK];
        for (int i = 0; i < n; i++) {                            /* the voicing, then the gain */
            float k = frac(i);
            float v = pre_hp.hp(x[i]);
            float band = mid_hi.tick(v) - mid_lo.tick(v);
            w[i] = (v + push_g.at(k) * band) * gain_s.at(k);
        }
        switch (mode_idx) {                                      /* the shaper, at 4x */
        case 0:
            up.run(w, n, [](float v) { return BOOST_V * os::sat(v * (1.0f / BOOST_V)); });
            break;
        case 1: {
            const float h = hard, off = od_off;
            up.run(w, n, [h, off](float v) {
                float soft = lopsided(v, OD_V, OD_BIAS, off);
                float cut = os::clamp(v, -OD_HARD_V, OD_HARD_V);
                return soft + h * (cut - soft);
            });
            break;
        }
        case 2: {
            const os::DiodeClipper &d = diodes;
            up.run(w, n, [&d](float v) { return d.tick(4.0f * os::sat(v * 0.25f)); });
            break;
        }
        default: {
            const float b = bias, off = bias_sat;
            up.run(w, n, [b, off](float v) { return lopsided(lopsided(v, FZ1_V, b, off) * FZ_STAGE, FZ2_V, b, off); });
            break;
        }
        }
        for (int i = 0; i < n; i++) {                            /* Tone, Bass, Level and Mix */
            float k = frac(i);
            float s = tone2.tick(tone1.tick(dc.tick(w[i])));
            s += bass_g.at(k) * bass_f.tick(s);
            float wet = s * out.at(k);
            y[i] = x[i] + mix_s.at(k) * (wet - x[i]);
        }
    }
};
OS_EFFECT(Quartet)
