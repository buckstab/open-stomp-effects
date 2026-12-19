/* Tumnus: the transparent "Klon-style" overdrive with an active three-band EQ, after Wampler's Tumnus Deluxe (Gain,
 * Level, Treble, Mids and Bass, and a Normal/Hot switch). Wampler publishes no schematic of the Deluxe, so this is
 * built from the topology of the Klon Centaur it descends from and from the Deluxe's documented controls, not from
 * its components. Volts throughout (1.0 = 1 V). It follows the structure of the SDK's example effects/ratt2.h (Open
 * Stomp, GPL-3.0), and takes its IIR oversampler from it unchanged.
 *
 *   gain stage    two paths added together: the clean signal, and a gained copy of it with its lows taken out
 *                 (250 Hz), which is why the bass stays tight and the drive sits in the mids and highs. The Gain
 *                 knob moves the weight from one to the other: the gained path's gain rises from 0 to 60 (35 dB)
 *                 as the clean path fades to half. Its bandwidth is the op-amp's gain-bandwidth (1 MHz) shared
 *                 out by that gain, so the top rounds off as you turn up
 *   Hot           the switch: twice the gained path's gain (+6 dB), for the higher-gain side of the pedal
 *   clipping      the sum goes to a soft ceiling (+-4 V on 9 V), then 1 k into two germanium diodes to ground
 *                 (solved exactly: os::DiodeClipper), a soft, low clip at about 0.3 V that leaves a lot of the
 *                 clean path's attack in
 *   EQ            after the clipping, three parallel first-order sections that add to the signal, so at noon it
 *                 is flat and can be ignored: Bass, a low shelf at 100 Hz; Mids, a broad band centred on about
 *                 750 Hz; Treble, a high shelf at 2.5 kHz. +-12 dB each
 *   Level         the output, -15 to +15 dB (not yet matched to bypass; see the README)
 *
 * The ceiling and the diodes run at 4x, with the IIR half-band filters (below). The two paths' mix, the corners,
 * the ranges and the EQ's centre are this model's choices. */
#pragma once
#include "os/osfx.h"

struct Tumnus : os::Effect<Tumnus> {
    static constexpr os::Info info = os::Info{"Tumnus Deluxe", os::Kind::Drive}.id("lib.tumnus").author("Open Stomp");
	static constexpr const char *ONOFF[2] = {"Off", "On"};
    os::Knob gain{"Gain", 0.0f, 1.0f, 0.3f};
    os::Knob level{"Level", 0.0f, 1.0f, 0.3f};
    os::Knob treble{"Treble", 0.0f, 1.0f, 0.5f};
    os::Knob mids{"Mids", 0.0f, 1.0f, 0.5f};
    os::Knob bass{"Bass", 0.0f, 1.0f, 0.5f};
    os::Knob hot{"Hot", ONOFF, 2, 0};                      		 /* below the middle: Normal; above: Hot */

    static constexpr float BOOST_MAX = 60.0f;                    /* gained path's gain at full Gain, Normal */
    static constexpr float CLEAN_MIN = 0.5f;                     /* clean path's gain at full Gain */
    static constexpr float GBW_HZ = 1.0e6f;                      /* op-amp gain-bandwidth */
    static constexpr float LOWCUT_HZ = 250.0f;                   /* the gained path's lows */
    static constexpr float EQ_DB = 12.0f;
    static constexpr float BASS_HZ = 100.0f;
    static constexpr float TREBLE_HZ = 2500.0f;
    static constexpr float MID_LO_HZ = 300.0f, MID_HI_HZ = 1900.0f;   /* the band's two corners (centre ~750 Hz) */
    static constexpr float MID_NORM = 1.38f;                     /* 1 / 0.72, the band's peak */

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

    os::LowPass1 lowcut, bandwidth, bass_f, mid_lo, mid_hi, treble_f;   /* (lowcut, treble_f: their high parts are used) */
    Up4 up;
    os::DiodeClipper diodes;
    os::DcBlock dc;
    os::Smooth boost, clean, bass_g, mid_g, treble_g, out;       /* (the three EQ ones hold gain - 1) */

    void init(os::Host &)
    {
        lowcut.set(LOWCUT_HZ, fs());
        bass_f.set(BASS_HZ, fs());
        treble_f.set(TREBLE_HZ, fs());
        mid_lo.set(MID_LO_HZ, fs());
        mid_hi.set(MID_HI_HZ, fs());
        diodes.set(1000.0f, os::diode::Ge, 4.0f);              /* (the stage never swings past 4 V) */
    }
    void reset()                                               /* (switched on again: all but the diode table) */
    {
        lowcut.reset(); bandwidth.reset(); bass_f.reset(); mid_lo.reset(); mid_hi.reset(); treble_f.reset();
        dc.reset(); up.reset();
        boost.reset(); clean.reset(); bass_g.reset(); mid_g.reset(); treble_g.reset(); out.reset();
    }
    void knobs_changed()
    {
        float g = os::taper_audio(gain);
        bool is_hot = hot.index();
        float k = BOOST_MAX * g * (is_hot ? 2.0f : 1.0f);
        boost.to(k);
        clean.to(1.0f - (1.0f - CLEAN_MIN) * g);
        bandwidth.set(os::clamp(GBW_HZ / (1.0f + k), 20.0f, 0.45f * fs()), fs());
        bass_g.to(os::db_to_gain(os::lin(bass, -EQ_DB, EQ_DB)) - 1.0f);
        mid_g.to(MID_NORM * (os::db_to_gain(os::lin(mids, -EQ_DB, EQ_DB)) - 1.0f));
        treble_g.to(os::db_to_gain(os::lin(treble, -EQ_DB, EQ_DB)) - 1.0f);
        out.to(os::db_to_gain(os::lin(level, -15.0f, 15.0f)));
    }
    void block()
    {
        boost.glide(glide_k()); clean.glide(glide_k());
        bass_g.glide(glide_k()); mid_g.glide(glide_k()); treble_g.glide(glide_k()); out.glide(glide_k());
    }
    void run(const float *x, float *y, int n)
    {
        float w[os::MAX_BLOCK];
        for (int i = 0; i < n; i++) {
            float k = frac(i);
            float v = x[i];
            float gained = bandwidth.tick(lowcut.hp(v) * boost.at(k));
            w[i] = v * clean.at(k) + gained;
        }
        const os::DiodeClipper &d = diodes;
        up.run(w, n, [&d](float v) { return d.tick(4.0f * os::sat(v * 0.25f)); });
        for (int i = 0; i < n; i++) {
            float k = frac(i);
            float v = dc.tick(w[i]);
            float lows = bass_f.tick(v);
            float band = mid_hi.tick(v) - mid_lo.tick(v);
            float highs = treble_f.hp(v);
            float s = v + bass_g.at(k) * lows + mid_g.at(k) * band + treble_g.at(k) * highs;
            y[i] = s * out.at(k);
        }
    }
};
OS_EFFECT(Tumnus)
