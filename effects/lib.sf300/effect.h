/* SuperFuzz: a three-mode fuzz and boost, after Behringer's SF300 Super Fuzz (Level, Gain, Bass and Treble, and a
 * Mode switch: Fuzz 1, Fuzz 2 and Gain Boost). Behringer publishes no schematic, so this is built from what the
 * pedal is documented to do, not from its components. Volts throughout (1.0 = 1 V). It follows the structure of
 * the SDK's example effects/ratt2.h (Open Stomp, GPL-3.0), and takes its IIR oversampler from it unchanged.
 *
 *   Gain         the drive into the shaper: 0 to +45 dB in the two fuzz modes, 0 to +20 dB in Gain Boost
 *   Modes
 *     Fuzz 1     the classic fuzz of the '60s and '70s: one lopsided transistor-style ceiling (+-2.5 V, off-centre),
 *                which squares the wave off unevenly and adds even harmonics: a ragged, spitting fuzz
 *     Fuzz 2     the grunge: a band of the mids (about 1 kHz, +9.5 dB) is pushed in ahead of two even ceilings in
 *                a row (+-1.5 V), a harder, tighter clip with the aggressive midrange bite
 *     Boost      "pure volume": a soft ceiling at +-4 V (9 V), so a hot signal only fattens up, for pushing an
 *                amp into overdrive
 *   EQ           after the shaper, two parallel first-order sections that add to the signal, so at noon it is flat:
 *                Bass, a low shelf at 120 Hz; Treble, a high shelf at 3 kHz. +-12 dB each
 *   Level        the output, -15 to +15 dB, on top of a trim per mode that brings the three near each other
 *                (roughly peak-matched to 0.5 V; not measured)
 *
 * The shaper runs at 4x, with the IIR half-band filters (below). Behringer gives no values, so the ceilings, the
 * off-centre amount, the Fuzz 2 band, the ranges, the corners and the trims are all this model's choices. */
#pragma once
#include "os/osfx.h"

struct SuperFuzz : os::Effect<SuperFuzz> {
    static constexpr os::Info info = os::Info{"Super Fuzz", os::Kind::Drive}.id("lib.sf300").author("Open Stomp");
	static constexpr const char *MODES[3] = {"Fuzz 1", "Fuzz 2", "Gain Boost"};
    os::Knob gain{"Gain", 0.0f, 1.0f, 0.3f};
    os::Knob level{"Level", 0.0f, 1.0f, 0.3f};
    os::Knob bass{"Bass", 0.0f, 1.0f, 0.5f};
    os::Knob treble{"Treble", 0.0f, 1.0f, 0.5f};
    //os::Knob mode{"Mode", 0.0f, 1.0f, 0.0f};                    
	os::Knob mode{"Mode", MODES, 3, 0};      					 /* three equal steps: Fuzz 1, Fuzz 2, Gain Boost */

    static constexpr float FUZZ_DB = 45.0f, BOOST_DB = 20.0f;    /* Gain at full */
    static constexpr float FUZZ1_V = 2.5f, BIAS = 0.35f;         /* volts; the ceiling's offset, as a fraction of it */
    static constexpr float FUZZ2_V = 1.5f, FUZZ2_STAGE = 3.0f;   /* volts; the gain between its two ceilings */
    static constexpr float BOOST_V = 4.0f;                       /* volts */
    static constexpr float MID_LO_HZ = 400.0f, MID_HI_HZ = 2500.0f;   /* Fuzz 2's band (centre ~1 kHz) */
    static constexpr float MID_PUSH = 2.0f * 1.38f;              /* x 1.38 to make the band's peak unity: +9.5 dB */
    static constexpr float EQ_DB = 12.0f;
    static constexpr float BASS_HZ = 120.0f, TREBLE_HZ = 3000.0f;
    static constexpr float MODE_TRIM_DB[3] = {-14.0f, -9.5f, 0.0f};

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

    os::LowPass1 mid_lo, mid_hi, bass_f, treble_f;               /* (treble_f: its high part is the treble) */
    Up4 up;
    os::DcBlock dc;
    os::Smooth drive, mid_g, bass_g, treble_g, out;              /* (bass_g, treble_g hold gain - 1; mid_g the push) */
    int mode_idx = 0;                                            /* 0 Fuzz 1, 1 Fuzz 2, 2 Gain Boost */
    float bias_sat = 0.0f;                                       /* os::sat(BIAS): Fuzz 1's ceiling's resting point */

    static float even(float v, float c) { return c * os::sat(v * (1.0f / c)); }
    static float lopsided(float v, float c, float off) { return c * (os::sat(v * (1.0f / c) + BIAS) - off); }

    void init(os::Host &)
    {
        mid_lo.set(MID_LO_HZ, fs());
        mid_hi.set(MID_HI_HZ, fs());
        bass_f.set(BASS_HZ, fs());
        treble_f.set(TREBLE_HZ, fs());
        bias_sat = os::sat(BIAS);
    }
    void reset()                                                 /* (switched on again) */
    {
        mid_lo.reset(); mid_hi.reset(); bass_f.reset(); treble_f.reset(); dc.reset(); up.reset();
        drive.reset(); mid_g.reset(); bass_g.reset(); treble_g.reset(); out.reset();
    }
    void knobs_changed()
    {
        //mode_idx = (int)os::lin(mode, 0.0f, 2.999f);
		mode_idx = mode.index();
        float range = mode_idx == 2 ? BOOST_DB : FUZZ_DB;
        drive.to(os::db_to_gain(os::lin(gain, 0.0f, range)));
        mid_g.to(mode_idx == 1 ? MID_PUSH : 0.0f);               /* (the band is only in Fuzz 2) */
        bass_g.to(os::db_to_gain(os::lin(bass, -EQ_DB, EQ_DB)) - 1.0f);
        treble_g.to(os::db_to_gain(os::lin(treble, -EQ_DB, EQ_DB)) - 1.0f);
        out.to(os::db_to_gain(os::lin(level, -15.0f, 15.0f) + MODE_TRIM_DB[mode_idx]));
    }
    void block()
    {
        drive.glide(glide_k()); mid_g.glide(glide_k());
        bass_g.glide(glide_k()); treble_g.glide(glide_k()); out.glide(glide_k());
    }
    void run(const float *x, float *y, int n)
    {
        float w[os::MAX_BLOCK];
        for (int i = 0; i < n; i++) {
            float k = frac(i);
            float v = x[i];
            float band = mid_hi.tick(v) - mid_lo.tick(v);
            w[i] = (v + mid_g.at(k) * band) * drive.at(k);
        }
        const float off = bias_sat;
        switch (mode_idx) {
        case 0:  up.run(w, n, [off](float v) { return lopsided(v, FUZZ1_V, off); }); break;
        case 1:  up.run(w, n, [](float v) { return even(even(v, FUZZ2_V) * FUZZ2_STAGE, FUZZ2_V); }); break;
        default: up.run(w, n, [](float v) { return even(v, BOOST_V); }); break;
        }
        for (int i = 0; i < n; i++) {
            float k = frac(i);
            float v = dc.tick(w[i]);
            float s = v + bass_g.at(k) * bass_f.tick(v) + treble_g.at(k) * treble_f.hp(v);
            y[i] = s * out.at(k);
        }
    }
};
OS_EFFECT(SuperFuzz)
