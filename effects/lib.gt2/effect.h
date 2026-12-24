/* SansAmp GT2: a tube-amp, cabinet and microphone emulator, after the Tech 21 SansAmp GT2 (Drive, Level, active Low
 * and High, and three 3-way Character switches: Amp, Mod and Mic). Tech 21 publishes no schematic (it says only that
 * the circuit is analog, with FET preamp and power-amp stages and its speaker simulation in the signal path), so this
 * is built from what each control is documented to do, not from its components. Volts throughout (1.0 = 1 V). It
 * follows the structure of the SDK's example effects/ratt2.h (Open Stomp, GPL-3.0), and takes its IIR oversampler
 * from it unchanged.
 *
 * Seven knobs, the build script's limit: Drive, Level, Low, High, Amp, Mod and Mic. The signal path, as on the
 * pedal, is amp, then speaker, then the post-EQ:
 *
 *   Amp      Tweed, British, California: the Fender, Marshall and Mesa/Boogie styles. Each is a base gain (0, 6, 12 dB),
 *            a tightness (the low cut ahead of the preamp: 80, 100, 140 Hz) and a voicing ahead of it: Tweed a little
 *            bright, British forward in the mids (+6 dB at 1.2 kHz), California tight with the mids scooped
 *   Mod      Clean (the stock amp), Hi Gain (an extra gain stage, as if a second 12AX7 were added: +6 dB and a second
 *            clipper in series), Hot Wired (extreme gain reserves with the mids cut and more treble and bass: +12 dB,
 *            the second clipper, a harder, lower ceiling, the mid voicing 6 dB down and the treble 3.5 dB up, and the
 *            low cut a third lower)
 *   Drive    the overall gain and overdrive, 0 to +24 dB on top of those
 *   preamp   the tube stages: each a soft, lopsided ceiling (os::sat, off-centre): Clean +-2 V; Hi Gain +-2 V, then
 *            +-1.5 V after 9.5 dB more gain; Hot Wired +-1.2 V then +-0.8 V. Run at 4x, with the IIR half-band filters
 *   Mic      the speaker and microphone: a speaker (a low bump at 120 Hz and a two-pole roll-off) with a mic at
 *            Classic (a distance away, smooth: roll-off 4.5 kHz), Center (close at the middle of the cone: more highs in
 *            the upper mids, +6 dB at 2.5 kHz, and more low end; roll-off 5.5 kHz) or Off Axis (close at the edge: smoother,
 *            less upper mid: roll-off 3.5 kHz)
 *   Low      active, cut or boost 12 dB, a low shelf at 125 Hz
 *   High     active, cut or boost 12 dB, a high shelf at 3.2 kHz
 *   Level    the output, -15 to +15 dB, on top of a trim per Mod that keeps Clean, Hi Gain and Hot Wired near each other
 *            (not measured)
 *
 * The EQ corners are those Tech 21 gives for its Character pedals (the GT2's own are not in the manual's text); every
 * other number is this model's choice. Not modeled: the buffered bypass. */
#pragma once
#include "os/osfx.h"

struct SansAmpGT2 : os::Effect<SansAmpGT2> {
    static constexpr os::Info info = os::Info{"GT2", os::Kind::Drive}.id("lib.gt2").author("Open Stomp");
    static constexpr const char *AMPS[3] = {"Tweed", "British", "California"};
    static constexpr const char *MODS[3] = {"Clean", "Hi Gain", "Hot Wired"};
    static constexpr const char *MICS[3] = {"Classic", "Center", "Off Axis"};
    os::Knob drive_knob{"Drive", 0.0f, 1.0f, 0.3f};
    os::Knob level{"Level", 0.0f, 1.0f, 0.3f};
    os::Knob low{"Low", 0.0f, 1.0f, 0.5f};
    os::Knob high{"High", 0.0f, 1.0f, 0.5f};
    os::Knob amp{"Amp", AMPS, 3, 1};
    os::Knob mod{"Mode", MODS, 3, 0};
    os::Knob mic{"Mic", MICS, 3, 1};

    static constexpr float DRIVE_DB = 24.0f;
    static constexpr float AMP_DB[3] = {0.0f, 6.0f, 12.0f}, MOD_DB[3] = {0.0f, 6.0f, 12.0f};
    static constexpr float AMP_LOWCUT_HZ[3] = {80.0f, 100.0f, 140.0f};
    static constexpr float AMP_MID[3] = {0.0f, 1.0f, -0.35f}, AMP_TREBLE[3] = {0.5f, 0.25f, 0.5f};   /* as gain - 1 */
    static constexpr float HOT_MID = -0.5f, HOT_TREBLE = 0.5f;
    static constexpr float MID_LO_HZ = 500.0f, MID_HI_HZ = 2900.0f, MID_NORM = 1.42f;   /* a band at about 1.2 kHz */
    static constexpr float TREBLE_HZ = 3000.0f;
    static constexpr float BIAS[3] = {0.15f, 0.15f, 0.25f};              /* the ceiling's offset, as a fraction of it */
    static constexpr float CLIP1[3] = {2.0f, 2.0f, 1.2f}, CLIP2[3] = {2.0f, 1.5f, 0.8f};   /* volts: the two stages */
    static constexpr float STAGE_GAIN = 3.0f;                            /* between the two (9.5 dB) */
    static constexpr float MOD_TRIM_DB[3] = {0.0f, 2.5f, 8.0f};
    static constexpr float OUT_TRIM_DB = -12.0f;                         /* the amp's volts down to an instrument's */
    static constexpr float CAB_LOW_HZ = 120.0f;
    static constexpr float MIC_HICUT_HZ[3] = {4500.0f, 5500.0f, 3500.0f};
    static constexpr float MIC_LOW[3] = {0.25f, 0.5f, 0.35f}, MIC_PRES[3] = {0.0f, 0.6f, 0.0f};   /* as gain - 1 */
    static constexpr float PRES_LO_HZ = 1300.0f, PRES_HI_HZ = 4900.0f, PRES_NORM = 1.7f;   /* a band at about 2.5 kHz */
    static constexpr float EQ_DB = 12.0f, LOW_HZ = 125.0f, HIGH_HZ = 3200.0f;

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

    os::LowPass1 pre_hp, mid_lo, mid_hi, tre_f;                          /* (pre_hp, tre_f: their high parts are used) */
    os::LowPass1 cab_low, cab_lp1, cab_lp2, pres_lo, pres_hi, eq_low, eq_high;
    Up4 up;
    os::DcBlock dc;
    os::Smooth drive, mid_g, tre_g, cab_low_g, pres_g, low_g, high_g, out;   /* (all but drive and out hold gain - 1) */
    int stages = 1;
    float c1 = 2.0f, c2 = 2.0f, bias = 0.15f, off = 0.0f;                /* the preamp's ceilings; os::sat(bias) */

    static float stage(float v, float c, float b, float o) { return c * (os::sat(v * (1.0f / c) + b) - o); }

    void init(os::Host &)
    {
        mid_lo.set(MID_LO_HZ, fs());
        mid_hi.set(MID_HI_HZ, fs());
        tre_f.set(TREBLE_HZ, fs());
        cab_low.set(CAB_LOW_HZ, fs());
        pres_lo.set(PRES_LO_HZ, fs());
        pres_hi.set(PRES_HI_HZ, fs());
        eq_low.set(LOW_HZ, fs());
        eq_high.set(HIGH_HZ, fs());
    }
    void reset()                                                         /* (switched on again) */
    {
        pre_hp.reset(); mid_lo.reset(); mid_hi.reset(); tre_f.reset();
        cab_low.reset(); cab_lp1.reset(); cab_lp2.reset(); pres_lo.reset(); pres_hi.reset(); eq_low.reset(); eq_high.reset();
        up.reset(); dc.reset();
        drive.reset(); mid_g.reset(); tre_g.reset(); cab_low_g.reset(); pres_g.reset(); low_g.reset(); high_g.reset();
        out.reset();
    }
    void knobs_changed()
    {
        int a = amp.index(), m = mod.index(), c = mic.index();
        bool hot = m == 2;
        drive.to(os::db_to_gain(os::lin(drive_knob, 0.0f, DRIVE_DB) + AMP_DB[a] + MOD_DB[m]));
        pre_hp.set(AMP_LOWCUT_HZ[a] * (hot ? 0.67f : 1.0f), fs());
        mid_g.to(MID_NORM * (AMP_MID[a] + (hot ? HOT_MID : 0.0f)));
        tre_g.to(AMP_TREBLE[a] + (hot ? HOT_TREBLE : 0.0f));
        stages = m == 0 ? 1 : 2;
        c1 = CLIP1[m]; c2 = CLIP2[m]; bias = BIAS[m]; off = os::sat(bias);
        float hz = MIC_HICUT_HZ[c];
        cab_lp1.set(os::clamp(hz, 20.0f, 0.45f * fs()), fs());
        cab_lp2.set(os::clamp(hz, 20.0f, 0.45f * fs()), fs());
        cab_low_g.to(MIC_LOW[c]);
        pres_g.to(PRES_NORM * MIC_PRES[c]);
        low_g.to(os::db_to_gain(os::lin(low, -EQ_DB, EQ_DB)) - 1.0f);
        high_g.to(os::db_to_gain(os::lin(high, -EQ_DB, EQ_DB)) - 1.0f);
        out.to(os::db_to_gain(os::lin(level, -15.0f, 15.0f) + OUT_TRIM_DB + MOD_TRIM_DB[m]));
    }
    void block()
    {
        drive.glide(glide_k()); mid_g.glide(glide_k()); tre_g.glide(glide_k()); cab_low_g.glide(glide_k());
        pres_g.glide(glide_k()); low_g.glide(glide_k()); high_g.glide(glide_k()); out.glide(glide_k());
    }
    void run(const float *x, float *y, int n)
    {
        float w[os::MAX_BLOCK];
        for (int i = 0; i < n; i++) {                            /* the amp's voicing and its gain */
            float k = frac(i);
            float v = pre_hp.hp(x[i]);
            float band = mid_hi.tick(v) - mid_lo.tick(v);
            w[i] = (v + mid_g.at(k) * band + tre_g.at(k) * tre_f.hp(v)) * drive.at(k);
        }
        const int st = stages;
        const float a1 = c1, a2 = c2, b = bias, o = off;
        up.run(w, n, [st, a1, a2, b, o](float v) {
            float s = stage(v, a1, b, o);                         /* the tube stages */
            return st == 1 ? s : stage(s * STAGE_GAIN, a2, b, o);
        });
        for (int i = 0; i < n; i++) {                            /* the speaker and the mic, then the post-EQ */
            float k = frac(i);
            float v = dc.tick(w[i]);
            float band = pres_hi.tick(v) - pres_lo.tick(v);
            float c = v + cab_low_g.at(k) * cab_low.tick(v) + pres_g.at(k) * band;
            c = cab_lp2.tick(cab_lp1.tick(c));
            float s = c + low_g.at(k) * eq_low.tick(c) + high_g.at(k) * eq_high.hp(c);
            y[i] = s * out.at(k);
        }
    }
};
OS_EFFECT(SansAmpGT2)
