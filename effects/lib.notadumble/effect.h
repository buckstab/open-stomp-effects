/* Notadumble: a two-channel pedal, after the JHS Notadümblë V2: an overdrive channel (Volume, Drive, EQ and
 * Presence) and a clean channel, the "Box It Later" (Output and Input), either alone or both in series, in either
 * order. JHS describes the circuits and the controls (jhspedals.info/products/notadumble-v2) but publishes no
 * schematic, so this is built from those descriptions, not from the components. Volts throughout (1.0 = 1 V). It
 * follows the structure of the SDK's example effects/ratt2.h (Open Stomp, GPL-3.0), and takes its IIR oversampler
 * from it unchanged: the whole signal passes through, mono.
 *
 * Seven knobs, the build script's limit: Channels, Volume, Drive, EQ, Presence, Output and Input. The pedal's two
 * footswitches and its Order slide switch are one knob here, Channels.
 *
 *   Channels  which channels are on and in what order, the pedal's two footswitches and Order switch in one:
 *               Drive        only the overdrive channel (the left footswitch)
 *               Clean        only the clean channel (the right footswitch)
 *               Drive>Clean  both, the overdrive first: a lead lift
 *               Clean>Drive  both, the clean first: the boost turns into a distortion driver
 *
 *   Overdrive channel  "the sustaining violin tone": a stripped-down, heavily modified Tube Screamer with unusual
 *             clipping and a different gain feel. A non-inverting op-amp gain stage, gain 1 + Rd x (the current in its
 *             legs to ground), so it rises with frequency: a leg from 720 Hz (4.7 k), as in a Screamer's mid hump, and a
 *             second leg from 2.6 kHz (15 k) that Presence opens; then the clipping, which is lopsided here (a soft
 *             ceiling at 0.8 V, off-centre, with even harmonics) rather than a Screamer's even diodes. Run at 4x
 *   Volume    the overdrive channel's volume, -15 to +15 dB (after a -6 dB trim)
 *   Drive     Rd, 0 to 500 k on an audio taper: the gain stage's gain is up to 40 dB at the top (more with Presence)
 *   EQ        an adjustable low-pass after the clipping, two poles, 700 Hz (left, more highs cut) to 9 kHz (right)
 *   Presence  the upper-mid and treble in the gain stage: how far the second leg is open, from none to all of it
 *
 *   Clean channel  the Box It Later, a buffered preamp boost: a JFET-style stage, a soft ceiling at +-4 V (os::sat) with a
 *             slight lopsidedness, which only fattens up a hot signal. At the base rate, as nothing here clips hard
 *   Output    the clean channel's output volume, -12 to +18 dB
 *   Input     not a gain control: it changes the impedance the signal sees, so the tone and feel: 0 is thinner and more
 *             precise, 10 is fuller and rounder. Here: a low cut from 140 Hz (0) down to 20 Hz (10), a roll-off from 14 kHz
 *             to 9 kHz, and up to +3.5 dB of low shelf at 150 Hz
 *
 * Not modeled: the effects loop (with no cable inserted it is bypassed, as here), the buffered bypass, and the real
 * impedance interaction with the guitar. The corners, ranges, ceilings and trims are this model's choices. */
#pragma once
#include "os/osfx.h"

struct Notadumble : os::Effect<Notadumble> {
    static constexpr os::Info info = os::Info{"Notadumble", os::Kind::Drive}.id("lib.notadumble").author("Open Stomp");
    static constexpr const char *CHANNELS[4] = {"Drive", "Clean", "Drive>Clean", "Clean>Drive"};
    os::Knob channels{"Channels", CHANNELS, 4, 0};
    os::Knob volume{"Volume", 0.0f, 1.0f, 0.4f};
    os::Knob drive_knob{"Drive", 0.0f, 1.0f, 0.3f};
    os::Knob eq{"EQ", 0.0f, 1.0f, 0.5f};
    os::Knob presence{"Presence", 0.0f, 1.0f, 0.5f};
    os::Knob output{"Output", 0.0f, 1.0f, 0.4f};
    os::Knob input{"Input", 0.0f, 1.0f, 0.5f};

    /* the overdrive channel */
    static constexpr float RD_MAX = 500e3f;                              /* the Drive pot, ohms */
    static constexpr float LEG1_HZ = 720.0f, LEG1_R = 4.7e3f, LEG2_HZ = 2600.0f, LEG2_R = 15e3f;
    static constexpr float OD_V = 0.8f, OD_BIAS = 0.15f;                 /* the lopsided ceiling, and its offset */
    static constexpr float EQ_LO_HZ = 700.0f, EQ_OCT = 3.7f;             /* 700 Hz .. 9 kHz */
    static constexpr float OD_TRIM_DB = -6.0f;
    /* the clean channel */
    static constexpr float CLEAN_LO_DB = -12.0f, CLEAN_HI_DB = 18.0f;
    static constexpr float FET_V = 4.0f, FET_BIAS = 0.08f;
    static constexpr float IN_HP_HZ = 140.0f, IN_HP_OCT = 2.8f;          /* 140 Hz .. 20 Hz as Input goes 0 .. 1 */
    static constexpr float IN_LP_HZ = 14000.0f, IN_LP_OCT = 0.64f;       /* 14 kHz .. 9 kHz */
    static constexpr float IN_SHELF_HZ = 150.0f, IN_SHELF_G = 0.5f;      /* +3.5 dB (as gain - 1) at full */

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

    os::LowPass1 leg1, leg2, eq1, eq2;                                   /* (legs: their high parts are the currents) */
    os::LowPass1 in_hp, in_lp, in_shelf;                                 /* (in_hp: its high part is used) */
    Up4 up;
    os::DcBlock dc_od, dc_clean;
    os::Smooth rd, pres, vol, out, shelf_g;                              /* (shelf_g holds gain - 1) */
    float od_off = 0.0f, fet_off = 0.0f;                                 /* os::sat of the two offsets */
    int chan = 0;

    static float lopsided(float v, float c, float b, float off) { return c * (os::sat(v * (1.0f / c) + b) - off); }

    void init(os::Host &)
    {
        leg1.set(LEG1_HZ, fs());
        leg2.set(LEG2_HZ, fs());
        in_shelf.set(IN_SHELF_HZ, fs());
        od_off = os::sat(OD_BIAS);
        fet_off = os::sat(FET_BIAS);
    }
    void reset()                                                         /* (switched on again) */
    {
        leg1.reset(); leg2.reset(); eq1.reset(); eq2.reset(); in_hp.reset(); in_lp.reset(); in_shelf.reset();
        up.reset(); dc_od.reset(); dc_clean.reset();
        rd.reset(); pres.reset(); vol.reset(); out.reset(); shelf_g.reset();
    }
    void knobs_changed()
    {
        chan = channels.index();
        rd.to(RD_MAX * os::taper_audio(drive_knob));
        pres.to(os::lin(presence, 0.0f, 1.0f));
        vol.to(os::db_to_gain(os::lin(volume, -15.0f, 15.0f) + OD_TRIM_DB));
        float hz = os::clamp(EQ_LO_HZ * os::exp2(EQ_OCT * os::lin(eq, 0.0f, 1.0f)), 20.0f, 0.45f * fs());
        eq1.set(hz, fs());
        eq2.set(hz, fs());
        out.to(os::db_to_gain(os::lin(output, CLEAN_LO_DB, CLEAN_HI_DB)));
        float t = os::lin(input, 0.0f, 1.0f);                            /* Input: 0 thin and precise .. 1 full and round */
        in_hp.set(os::clamp(IN_HP_HZ * os::exp2(-IN_HP_OCT * t), 5.0f, 0.45f * fs()), fs());
        in_lp.set(os::clamp(IN_LP_HZ * os::exp2(-IN_LP_OCT * t), 20.0f, 0.45f * fs()), fs());
        shelf_g.to(IN_SHELF_G * t);
    }
    void block()
    {
        rd.glide(glide_k()); pres.glide(glide_k()); vol.glide(glide_k()); out.glide(glide_k()); shelf_g.glide(glide_k());
    }
    void overdrive(float *buf, int n)                                    /* the overdrive channel, in place */
    {
        for (int i = 0; i < n; i++) {
            float k = frac(i), v = buf[i];
            float current = leg1.hp(v) * (1.0f / LEG1_R) + pres.at(k) * leg2.hp(v) * (1.0f / LEG2_R);
            buf[i] = v + rd.at(k) * current;
        }
        const float off = od_off;
        up.run(buf, n, [off](float v) { return lopsided(4.0f * os::sat(v * 0.25f), OD_V, OD_BIAS, off); });
        for (int i = 0; i < n; i++) buf[i] = eq2.tick(eq1.tick(dc_od.tick(buf[i]))) * vol.at(frac(i));
    }
    void clean(float *buf, int n)                                        /* the clean channel, in place */
    {
        for (int i = 0; i < n; i++) {
            float k = frac(i);
            float v = in_hp.hp(buf[i]);                                  /* Input: the low cut ... */
            v = in_lp.tick(v);                                           /* ... and the roll-off ... */
            v += shelf_g.at(k) * in_shelf.tick(v);                       /* ... and the fullness */
            buf[i] = dc_clean.tick(lopsided(v * out.at(k), FET_V, FET_BIAS, fet_off));
        }
    }
    void run(const float *x, float *y, int n)
    {
        for (int i = 0; i < n; i++) y[i] = x[i];
        switch (chan) {
        case 0: overdrive(y, n); break;
        case 1: clean(y, n); break;
        case 2: overdrive(y, n); clean(y, n); break;
        default: clean(y, n); overdrive(y, n); break;
        }
    }
};
OS_EFFECT(Notadumble)
