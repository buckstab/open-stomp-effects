/* Pugilist: two independent distortion engines in one, after the Fender Pugilist Distortion V2 (each engine with its
 * own Gain, Tone and Level, a three-way Path switch, and global Mid Cut and Bass Boost switches). Fender publishes no
 * schematic, so this is built from what each part is documented to do, not from its components. Volts throughout
 * (1.0 = 1 V). It follows the structure of the SDK's example effects/ratt2.h (Open Stomp, GPL-3.0), and takes its IIR
 * oversampler from it unchanged (one for each engine).
 *
 * Seven knobs, the build script's limit: Gain A, Gain B, Tone, Level, Path, Mid Cut and Bass Boost. To fit the pedal
 * into them, its two Tone knobs are one and its two Level knobs are one (see below).
 *
 *   Engine A  "the Drive circuit": bright, treble-focused lead tones. A non-inverting gain stage, gain 1 + Rg / Z, whose
 *             one leg to ground (4.7 k + a corner at 720 Hz) passes current only above it, so the lows are not driven
 *             and the drive is tight and forward; then 1 k into two silicon diodes (os::DiodeClipper), hard at
 *             about 0.6 V
 *   Engine B  "the Distortion circuit": heavier, thicker distortion. The same kind of gain stage but with its leg at
 *             70 Hz (2.2 k), so the lows are driven too, then two soft, lopsided ceilings in a row (+-1.5 V, then
 *             +-1.0 V after 9.5 dB more gain), the thick compressed clip of cascaded tube-like stages
 *   Gain A, Gain B  each engine's Rg, 0 to 250 k on an audio taper: the gain stage's gain is up to 34 dB (A) and 41 dB
 *             (B) at the top
 *   Tone      one knob for both engines: each engine's two-pole low-pass, A 1 kHz to 10 kHz and B 700 Hz to 6 kHz
 *   Level     one knob for the output, -18 to +12 dB, after the engines. Each engine's own output is a fixed trim that
 *             keeps B (a taller clip) near A
 *   Path      Series A>B, Series B>A or Parallel. In Series one engine feeds the other, like switching between channels
 *             of an amp; in Parallel the two run side by side, added at -3 dB each. With one Level the two engines can
 *             no longer be balanced by their own Levels (the pedal's way, in Parallel): use Gain A and Gain B
 *   Mid Cut   a switch: a mid scoop of -6 dB at 700 Hz
 *   Bass Boost  a switch: a +6 dB low shelf at 100 Hz that fattens the tone
 *
 * Not modeled: the two footswitches (to use one engine alone, turn the other's Gain to zero and Path to Series), the
 * buffered bypass and the Multiswitch. The leg corners and resistors, the ceilings, the Tone ranges and the trims are
 * all this model's choices. */
#pragma once
#include "os/osfx.h"

struct Pugilist : os::Effect<Pugilist> {
    static constexpr os::Info info = os::Info{"Pugilist", os::Kind::Drive}.id("lib.pugilist").author("Open Stomp");
    static constexpr const char *PATHS[3] = {"Series A>B", "Series B>A", "Parallel"};
    static constexpr const char *ONOFF[2] = {"Off", "On"};
    os::Knob gain_a{"Gain A", 0.0f, 1.0f, 0.3f};
    os::Knob gain_b{"Gain B", 0.0f, 1.0f, 0.3f};
    os::Knob tone{"Tone", 0.0f, 1.0f, 0.5f};
    os::Knob level{"Level", 0.0f, 1.0f, 0.3f};
    os::Knob path{"Path", PATHS, 3, 2};
    os::Knob mid_cut{"Mid Cut", ONOFF, 2, 0};
    os::Knob bass_boost{"Bass Boost", ONOFF, 2, 0};

    static constexpr float MID_LO_HZ = 250.0f, MID_HI_HZ = 1900.0f, MID_G = -0.65f;   /* -0.5 x 1.3: a band at 700 Hz, -6 dB */
    static constexpr float BASS_HZ = 100.0f, BASS_G = 1.0f;              /* +6 dB */
    static constexpr float RG_MAX = 250e3f;                              /* the gain pot, ohms */
    static constexpr float LEG_HZ[2] = {720.0f, 70.0f}, LEG_R[2] = {4.7e3f, 2.2e3f};   /* each engine's leg */
    static constexpr float TONE_LO_HZ[2] = {1000.0f, 700.0f}, TONE_OCT[2] = {3.3f, 3.1f};
    static constexpr float B1_V = 1.5f, B2_V = 1.0f, B_STAGE = 3.0f, BIAS = 0.2f;   /* engine B's two ceilings */
    static constexpr float TRIM_DB[2] = {0.0f, -4.5f};                   /* each engine's fixed output */
    static constexpr float PARALLEL = 0.70710678f;                       /* -3 dB each, when they are added */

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

    os::LowPass1 leg[2], tone1[2], tone2[2];                             /* (leg: its high part is the current) */
    os::LowPass1 bass_f, mid_lo, mid_hi;
    Up4 up[2];
    os::DiodeClipper diodes;
    os::DcBlock dc[2];
    os::Smooth rg[2], out, bass_g, mid_g;                                /* (bass_g, mid_g hold gain - 1) */
    float trim_g[2] = {1.0f, 1.0f};                                      /* each engine's fixed output */
    float bias_sat = 0.0f;                                               /* os::sat(BIAS): engine B's ceilings' resting point */
    int path_idx = 0;

    static float stage(float v, float c, float off) { return c * (os::sat(v * (1.0f / c) + BIAS) - off); }

    void init(os::Host &)
    {
        for (int e = 0; e < 2; e++) leg[e].set(LEG_HZ[e], fs());
        bass_f.set(BASS_HZ, fs());
        mid_lo.set(MID_LO_HZ, fs());
        mid_hi.set(MID_HI_HZ, fs());
        diodes.set(1000.0f, os::diode::Si, 4.0f);              /* (the op-amp never swings past 4 V) */
        bias_sat = os::sat(BIAS);
    }
    void reset()                                               /* (switched on again: all but the diode table) */
    {
        for (int e = 0; e < 2; e++) {
            leg[e].reset(); tone1[e].reset(); tone2[e].reset(); up[e].reset(); dc[e].reset(); rg[e].reset();
        }
        bass_f.reset(); mid_lo.reset(); mid_hi.reset();
        out.reset(); bass_g.reset(); mid_g.reset();
    }
    void knobs_changed()
    {
        path_idx = path.index();
        rg[0].to(RG_MAX * os::taper_audio(gain_a));
        rg[1].to(RG_MAX * os::taper_audio(gain_b));
        for (int e = 0; e < 2; e++) trim_g[e] = os::db_to_gain(TRIM_DB[e]);
        out.to(os::db_to_gain(os::lin(level, -18.0f, 12.0f)));
        float t = os::lin(tone, 0.0f, 1.0f);                     /* one Tone, both engines, each in its own range */
        for (int e = 0; e < 2; e++) {
            float hz = os::clamp(TONE_LO_HZ[e] * os::exp2(TONE_OCT[e] * t), 20.0f, 0.45f * fs());
            tone1[e].set(hz, fs());
            tone2[e].set(hz, fs());
        }
        bass_g.to(bass_boost.index() ? BASS_G : 0.0f);
        mid_g.to(mid_cut.index() ? MID_G : 0.0f);
    }
    void block()
    {
        for (int e = 0; e < 2; e++) rg[e].glide(glide_k());
        out.glide(glide_k()); bass_g.glide(glide_k()); mid_g.glide(glide_k());
    }
    /* one engine, in place: its gain stage, its clipping at 4x, then its Tone and its fixed output */
    void engine(int e, float *buf, int n)
    {
        const float inv_r = 1.0f / LEG_R[e];
        for (int i = 0; i < n; i++) {
            float v = buf[i];
            buf[i] = v + rg[e].at(frac(i)) * (leg[e].hp(v) * inv_r);
        }
        if (e == 0) {
            const os::DiodeClipper &d = diodes;
            up[0].run(buf, n, [&d](float v) { return d.tick(4.0f * os::sat(v * 0.25f)); });
        } else {
            const float off = bias_sat;
            up[1].run(buf, n, [off](float v) { return stage(stage(v, B1_V, off) * B_STAGE, B2_V, off); });
        }
        const float g = trim_g[e];
        for (int i = 0; i < n; i++) buf[i] = tone2[e].tick(tone1[e].tick(dc[e].tick(buf[i]))) * g;
    }
    void run(const float *x, float *y, int n)
    {
        float w1[os::MAX_BLOCK], w2[os::MAX_BLOCK];
        if (path_idx == 2) {                                     /* Parallel: side by side */
            for (int i = 0; i < n; i++) w1[i] = w2[i] = x[i];
            engine(0, w1, n);
            engine(1, w2, n);
            for (int i = 0; i < n; i++) w1[i] = (w1[i] + w2[i]) * PARALLEL;
        } else {                                                 /* Series: one into the other */
            int first = path_idx == 0 ? 0 : 1;
            for (int i = 0; i < n; i++) w1[i] = x[i];
            engine(first, w1, n);
            engine(1 - first, w1, n);
        }
        for (int i = 0; i < n; i++) {                            /* Bass Boost, Mid Cut, then the Level */
            float k = frac(i);
            float v = w1[i];
            v += bass_g.at(k) * bass_f.tick(w1[i]);
            v += mid_g.at(k) * (mid_hi.tick(w1[i]) - mid_lo.tick(w1[i]));
            y[i] = v * out.at(k);
        }
    }
};
OS_EFFECT(Pugilist)
