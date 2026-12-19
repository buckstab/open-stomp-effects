/* PackRat: six of the Pro Co RAT's versions in one effect, after JHS's PackRat (Volume, Distortion, Filter and a Mode
 * switch). Volts throughout (1.0 = 1 V). It starts from the SDK's example effects/ratt2.h (Open Stomp, GPL-3.0),
 * which is the RAT circuit all the modes share, and takes its IIR oversampler and its loudness table from it.
 *
 *   gain stage   the RAT's: a non-inverting LM308, gain 1 + Rdist / Z, Z two RC legs to ground (47 R + 2.2 uF, from
 *                1.5 kHz, and 560 R + 4.7 uF, from 60 Hz), 100 pF across Rdist, the op-amp's 1 MHz gain-bandwidth
 *                shared out by the gain, slewing at 0.3 V/us and swinging about +-4 V on 9 V
 *   Filter       the passive low-pass after the clipping, 1.5 k + the pot (100 k) into 3.3 nF
 *
 *   the Modes (all that JHS and the circuits' makers have published of them):
 *     OG      1979-83 "big box": 1 k into two silicon diodes (1N914), hard clipping. Its Tone control turns the
 *             other way from the later Filter (clockwise is brighter), on a linear taper
 *     White   1984-86 "small box": the same circuit, with the Filter reversed (clockwise is darker) and on an
 *             audio taper
 *     Turbo   1989: the same, but with LEDs, which clip higher (about 1.7 V), so it is touchier and takes more
 *             to saturate
 *     BRAT    1997: the hard silicon clipping plus a soft clipping stage ahead of it, rounding the drive. (Its
 *             input buffer does not change the sound, and is left out)
 *     Dirty   2004 ("You Dirty RAT"): germanium diodes, the lowest and fattest clip, the most saturation
 *     LA      1986: no diodes at all: the op-amp is overloaded and clips on its rails (+-4 V)
 *
 * The clipping and the op-amp's slew and swing run at 4x, with the IIR half-band filters (below). Left out of
 * every mode, because their values are not published: the capacitor changes of BRAT, Dirty and LA, and the three
 * modes JHS gives no circuit for (Landgraff MO'D, Caroline, JHS Mode). Which way the Filter turns, the OG's
 * taper and each mode's loudness trim are this model's readings of what is published. */
#pragma once
#include "os/osfx.h"

struct PackRat : os::Effect<PackRat> {
    static constexpr os::Info info = os::Info{"PackRat", os::Kind::Drive}.id("lib.packrat").author("Open Stomp");
	static constexpr const char *MODES[9] = {"OG", "White", "Turbo", "BRAT", "Dirty", "LA", "Landgraff MO'D", "C Wave Cannon", "JHS Mode"};
    os::Knob volume{"Volume", 0.0f, 1.0f, 0.3f};
	os::Knob distortion{"Distortion", 0.0f, 1.0f, 0.3f};
    os::Knob filter{"Filter", 0.0f, 1.0f, 0.4f};
    //os::Knob mode{"Mode", 0.0f, 5.0f, 0.0f};                    /* six equal steps: OG, White, Turbo, BRAT, Dirty, LA */
	os::Knob mode{"Mode", MODES, 9, 0};
    
	/* dB to add at Distortion 0, 1/4, 1/2, 3/4, 1 for Volume at noon to match bypass in the silicon modes (the
     * Ratt2's: halfway between a bass recording and a guitar one) */
    static constexpr float LOUDNESS[5] = {-3.75f, -13.80f, -15.45f, -16.01f, -16.20f};
    /* each mode's trim on top of that, in dB, so the modes stay near each other in loudness: roughly the ratio
     * of their clipping levels to the silicon diodes' 0.6 V (LED 1.7 V, germanium 0.3 V, the rails 4 V; not
     * measured) */
    static constexpr float MODE_TRIM_DB[6] = {0.0f, 0.0f, -9.0f, 0.0f, 6.0f, -16.0f};
    static constexpr float CEILING = 4.0f;                      /* volts: the op-amp's swing */
    static constexpr float SOFT = 1.0f;                         /* volts: BRAT's soft clipping stage */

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

    os::LowPass1 leg1, leg2, feedback_cap, bandwidth, tone;    /* (legs: their high parts are the currents) */
    Up4 up;
    os::Slew slew;
    os::DiodeClipper silicon, led, germanium;                  /* (one table each, built once) */
    os::DcBlock dc;
    os::Smooth rdist, out;
    int mode_idx = 0;                                          /* 0 OG, 1 White, 2 Turbo, 3 BRAT, 4 Dirty, 5 LA */

    void init(os::Host &)
    {
        leg1.set(os::rc_hz(47.0f, 2.2e-6f), fs());             /* 1.5 kHz */
        leg2.set(os::rc_hz(560.0f, 4.7e-6f), fs());            /* 60 Hz */
        slew.set(0.3f, 4.0f * fs());
        silicon.set(1000.0f, os::diode::Si, 4.0f);             /* (the op-amp never swings past 4 V) */
        led.set(1000.0f, os::diode::LedRed, 4.0f);
        germanium.set(1000.0f, os::diode::Ge, 4.0f);
    }
    void reset()                                               /* (switched on again: all but the diode tables) */
    {
        leg1.reset(); leg2.reset(); feedback_cap.reset(); bandwidth.reset(); tone.reset(); dc.reset();
        up.reset(); slew.reset(); rdist.reset(); out.reset();
    }
    void knobs_changed()
    {
        //mode_idx = (int)os::lin(mode, 0.0f, 5.999f);
		mode_idx = mode.index();
		float r = 100.0f + 100e3f * os::taper_audio(distortion);   /* the pot, and a little left at zero */
        rdist.to(r);
        feedback_cap.set(os::clamp(os::rc_hz(r, 100e-12f), 20.0f, 0.45f * fs()), fs());
        bandwidth.set(os::clamp(1.0e6f / (1.0f + r / 47.0f), 20.0f, 0.45f * fs()), fs());
        /* the Filter's pot: the OG's Tone is linear and clockwise is brighter; the rest are on an audio taper
         * and clockwise is darker */
        float pot = mode_idx == 0 ? 100e3f * os::lin(filter, 1.0f, 0.0f) : 100e3f * os::taper_audio(filter);
        tone.set(os::clamp(os::rc_hz(1500.0f + pot, 3.3e-9f), 20.0f, 0.45f * fs()), fs());
        out.to(os::db_to_gain(os::lin(volume, -15.0f, 15.0f) + os::table(LOUDNESS, distortion) + MODE_TRIM_DB[mode_idx]));
    }
    void block() { rdist.glide(glide_k()); out.glide(glide_k()); }
    void run(const float *x, float *y, int n)
    {
        float w[os::MAX_BLOCK];
        for (int i = 0; i < n; i++) {
            float v = x[i];
            float current = leg1.hp(v) * (1.0f / 47.0f) + leg2.hp(v) * (1.0f / 560.0f);   /* amps per volt */
            float boost = feedback_cap.tick(rdist.at(frac(i)) * current);
            w[i] = bandwidth.tick(v + boost);
        }
        os::Slew &s = slew;
        const os::DiodeClipper *d = mode_idx == 2 ? &led : mode_idx == 4 ? &germanium : &silicon;
        const bool rails = mode_idx == 5, soft = mode_idx == 3;
        up.run(w, n, [&s, d, rails, soft](float v) {
            v = s.tick(v);
            if (rails) return os::clamp(v, -CEILING, CEILING);              /* LA: no diodes, the op-amp clips */
            if (soft) v = SOFT * os::sat(v * (1.0f / SOFT));                /* BRAT: soft clipping first */
            return d->tick(CEILING * os::sat(v * (1.0f / CEILING)));
        });
        for (int i = 0; i < n; i++) y[i] = tone.tick(dc.tick(w[i])) * out.at(frac(i));
    }
};
OS_EFFECT(PackRat)
