/* Combo Deluxe 65: a '65 blackface Deluxe Reverb in a pedal, after the TC Electronic Ampworx Combo Deluxe 65' (Reverb,
 * Gain, Level, Bass, Middle and Treble, a Green/Red channel footswitch, a reverb footswitch, and a Bright switch and
 * a Reverb Tone trim on the back). TC Electronic says it models the amp "at the component level" and publishes no
 * circuit, so this is built from the amp's well-known structure and from what TC documents of the pedal, not from its
 * model. Volts throughout (1.0 = 1 V). It follows the structure of the SDK's example effects/ratt2.h (Open Stomp,
 * GPL-3.0), and takes its IIR oversampler from it unchanged: the whole signal passes through, mono.
 *
 * Seven knobs, the build script's limit: Channel, Gain, Level, Reverb, Bass, Middle and Treble. The pedal's back-panel
 * Bright switch and Reverb Tone, and its optional cab sim, are the constants BRIGHT, REVERB_TONE and CAB_SIM below.
 * The amp's signal path, as on the real thing:
 *
 *   Gain       the amp's Volume control as an input pot (audio taper): the V1 stage's input level. Breakup comes in
 *              about the middle of its range, and TC's own review notes put it nearer 6
 *   V1         the first 12AX7 stage: gain 30 (Green) or 60 (Red), into a lopsided soft ceiling (+-3 V, off-centre
 *              like a tube), at 4x
 *   tone stack the Fender passive stack, as three bands that add (below 150 Hz, 150 Hz .. 2 kHz, above 2 kHz): the
 *              Bass, Middle and Treble controls set each band's gain, from -26 to -12 dB (Bass, Treble) and -34 to
 *              -14 dB (Middle), so at noon the mids sit 5 dB under the lows and highs, the blackface scoop
 *   V2         the recovery stage: +20 dB, into a gentle ceiling (+-4 V) at the base rate
 *   spring reverb  fed from the preamp's output and returned before the power amp, as in the amp, so the reverb
 *              is compressed by it too. Here a feedback delay network (the SDK's usual reverb core) with strongly ringing
 *              diffusers (0.75) and a 2.6 s decay: an approximation of a spring, where the pedal convolves the
 *              4-second impulse response of an original tank. Reverb is its level (audio taper); at zero it is off,
 *              as with the reverb footswitch
 *   power amp  the 6V6 push-pull stage: a symmetric soft ceiling at +-1.5 V, at 4x
 *   Level      the output volume, -12 to +12 dB (after the power amp, as on the pedal), on top of a trim
 *   Channel    Green is the normal clean channel; Red has more gain (+6 dB) and a slightly different voicing (here: the
 *              low cut a little higher, 100 Hz against 60, and 2 dB more mids). The real pedal stores a separate
 *              set of knob settings for each channel; here the six knobs are shared
 *
 * The back-panel Bright switch (a treble bleed across the gain pot, for darker pickups) is BRIGHT, off. CAB_SIM is the
 * optional 1x12 Celestion G12M cab simulation of the DI and headphone outputs (off here: the pedal's main output
 * has none): a low bump at 100 Hz, a +6 dB presence at 2.5 kHz and a two-pole roll-off at 5 kHz.
 *
 * Not modeled: the real impulse response, the amp's vibrato (the pedal has none), the headphone and DI outputs, the
 * optional bypass mode of the Channel footswitch, and USB. The stage gains, ceilings, the stack's levels and the Red
 * voicing are this model's choices. */
#pragma once
#include "os/osfx.h"

namespace cd65 {

/* One ring of N samples for many lines, addressed from a pointer that steps back a sample each sample: what was
 * written at offset o is read at offset o + d, d samples later. Each line owns a stretch of offsets, laid out at
 * compile time (the offsets and the mask become constants in the code). */
template <uint32_t N> struct Tank {
    static constexpr uint32_t MASK = N - 1;
    float *b = nullptr;
    uint32_t p = 0;
    bool init(os::Host &h) { b = h.alloc(N); return b != nullptr; }
    void clear() { for (uint32_t i = 0; i < N; i++) b[i] = 0.0f; }
    void step() { p = (p - 1) & MASK; }
    float rd(uint32_t o) const { return b[(p + o) & MASK]; }
    float rdf(uint32_t o, float d) const
    {
        uint32_t i = (uint32_t)d;
        float f = d - (float)i, a = rd(o + i);
        return a + (rd(o + i + 1) - a) * f;
    }
    void wr(uint32_t o, float v) { b[(p + o) & MASK] = v; }
    float ap(uint32_t o, uint32_t d, float x, float g)             /* a Schroeder all-pass, d samples long */
    {
        float y = rd(o + d), v = x + g * y;
        wr(o, v);
        return y - g * v;
    }
};
template <int K> struct Layout { uint32_t o[K]; };
template <int K> constexpr Layout<K> lay(const int (&len)[K], int extra)   /* stretches, one after another */
{
    Layout<K> l{};
    uint32_t t = 0;
    for (int i = 0; i < K; i++) { l.o[i] = t; t += (uint32_t)(len[i] + extra) + 2; }
    return l;
}

} // namespace cd65

struct ComboDeluxe65 : os::Effect<ComboDeluxe65> {
    static constexpr os::Info info = os::Info{"Combo Deluxe 65", os::Kind::Drive}.id("lib.combo-deluxe-65")
                                         .author("Open Stomp").ring_out();
    static constexpr const char *CHANNELS[2] = {"Green", "Red"};
    os::Knob channel{"Channel", CHANNELS, 2, 0};
    os::Knob gain{"Gain", 0.0f, 1.0f, 0.5f};
    os::Knob level{"Level", 0.0f, 1.0f, 0.5f};
    os::Knob reverb_knob{"Reverb", 0.0f, 1.0f, 0.3f};
    os::Knob bass{"Bass", 0.0f, 1.0f, 0.5f};
    os::Knob middle{"Middle", 0.0f, 1.0f, 0.5f};
    os::Knob treble{"Treble", 0.0f, 1.0f, 0.5f};

    /* the pedal's back panel and its cab sim */
    static constexpr bool BRIGHT = false, CAB_SIM = false;
    static constexpr float REVERB_TONE = 0.5f;                           /* 0 .. 1; noon, as TC advises */
    static constexpr float BRIGHT_HZ = 2000.0f, BRIGHT_G = 0.8f;

    static constexpr float V1_GAIN[2] = {30.0f, 60.0f}, V1_V = 3.0f, V1_BIAS = 0.12f;
    static constexpr float LOWCUT_HZ[2] = {60.0f, 100.0f}, RED_MID_DB = 2.0f;
    static constexpr float LOW_HZ = 150.0f, HIGH_HZ = 2000.0f;           /* the stack's bands */
    static constexpr float V2_GAIN_DB = 20.0f, V2_V = 4.0f;
    static constexpr float POWER_V = 1.5f;
    static constexpr float OUT_TRIM_DB = -12.0f;
    static constexpr float REVERB_MAX = 1.2f;
    static constexpr float REVERB_T60 = 2.6f;
    /* the optional cab sim */
    static constexpr float CAB_LOW_HZ = 100.0f, CAB_LOW_G = 0.4f, CAB_HICUT_HZ = 5000.0f;
    static constexpr float PRES_LO_HZ = 1300.0f, PRES_HI_HZ = 4900.0f, PRES_NORM = 1.7f, PRES_G = 0.6f;

    static constexpr int LINES[4] = {1327, 1699, 2113, 2539}, DIFF[4] = {113, 211, 337, 479};
    static constexpr int MOD = 6, ROOM = 2 * MOD + 4;                    /* the gentle wobble, each way; the lines' room */
    static constexpr int SIZES[8] = {LINES[0] + ROOM, LINES[1] + ROOM, LINES[2] + ROOM, LINES[3] + ROOM, DIFF[0], DIFF[1],
                                     DIFF[2], DIFF[3]};
    static constexpr cd65::Layout<8> L = cd65::lay(SIZES, 0);
    static_assert(L.o[7] + DIFF[3] + 2 <= 16384, "the ring holds every line");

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

    cd65::Tank<16384> t;
    os::LowPass1 pre_hp, bright_hp, lo_f, hi_f, out_lp;                  /* (pre_hp, bright_hp: their high parts are used) */
    os::LowPass1 cab_low, cab_lp1, cab_lp2, pres_lo, pres_hi;
    Up4 up1, up2;
    os::DcBlock dc1, dc2;
    os::Smooth pot, gl, gm, gh, rv, out;
    float g[4] = {}, z[4] = {}, m0[4] = {}, m1[4] = {};                  /* line gains, damping; wobble at block ends */
    float ph = 0.0f, damp = 0.5f, v1_gain = 30.0f, v1_off = 0.0f, v2_g = 10.0f;
    int chan = 0;

    static float lopsided(float v, float c, float b, float off) { return c * (os::sat(v * (1.0f / c) + b) - off); }

    void init(os::Host &h)
    {
        t.init(h);
        lo_f.set(LOW_HZ, fs());
        hi_f.set(HIGH_HZ, fs());
        bright_hp.set(BRIGHT_HZ, fs());
        os::LowPass1 lp;
        lp.set(os::clamp(1000.0f * os::exp2(3.5f * REVERB_TONE), 20.0f, 0.45f * fs()), fs());
        damp = lp.a;
        out_lp.a = lp.a;
        cab_low.set(CAB_LOW_HZ, fs());
        cab_lp1.set(CAB_HICUT_HZ, fs());
        cab_lp2.set(CAB_HICUT_HZ, fs());
        pres_lo.set(PRES_LO_HZ, fs());
        pres_hi.set(PRES_HI_HZ, fs());
        v1_off = os::sat(V1_BIAS);
        v2_g = os::db_to_gain(V2_GAIN_DB);
    }
    void reset()
    {
        t.clear();
        for (int j = 0; j < 4; j++) z[j] = 0.0f;
        pre_hp.reset(); bright_hp.reset(); lo_f.reset(); hi_f.reset(); out_lp.reset();
        cab_low.reset(); cab_lp1.reset(); cab_lp2.reset(); pres_lo.reset(); pres_hi.reset();
        up1.reset(); up2.reset(); dc1.reset(); dc2.reset();
        pot.reset(); gl.reset(); gm.reset(); gh.reset(); rv.reset(); out.reset();
    }
    void knobs_changed()
    {
        chan = channel.index();
        v1_gain = V1_GAIN[chan];
        pre_hp.set(LOWCUT_HZ[chan], fs());
        pot.to(os::taper_audio(gain));
        gl.to(os::db_to_gain(os::lin(bass, -26.0f, -12.0f)));
        gm.to(os::db_to_gain(os::lin(middle, -34.0f, -14.0f) + (chan == 1 ? RED_MID_DB : 0.0f)));
        gh.to(os::db_to_gain(os::lin(treble, -26.0f, -12.0f)));
        rv.to(REVERB_MAX * os::taper_audio(reverb_knob));
        out.to(os::db_to_gain(os::lin(level, -12.0f, 12.0f) + OUT_TRIM_DB));
    }
    void block()
    {
        pot.glide(glide_k()); gl.glide(glide_k()); gm.glide(glide_k()); gh.glide(glide_k()); rv.glide(glide_k());
        out.glide(glide_k());
        for (int j = 0; j < 4; j++) g[j] = os::decay_gain(LINES[j] + MOD, REVERB_T60, fs());
        for (int j = 0; j < 4; j++) {
            m0[j] = m1[j];
            float p = ph + 0.25f * (float)j;
            m1[j] = (float)(LINES[j] + MOD + 2) + (float)MOD * os::cos(os::two_pi * (p >= 1.0f ? p - 1.0f : p));
        }
        ph += 0.4f * (float)n() / fs();
        if (ph >= 1.0f) ph -= 1.0f;
    }
    float spring(float in, float k)                                      /* the spring: one output */
    {
        /* (members into locals first: after a write to a line the compiler would read them again) */
        float a = damp, x = in * 0.5f, zz[4], gg[4], dd[4];
        #pragma GCC unroll 4
        for (int j = 0; j < 4; j++) { zz[j] = z[j]; gg[j] = g[j]; dd[j] = m0[j] + (m1[j] - m0[j]) * k; }
        #pragma GCC unroll 4
        for (int j = 0; j < 4; j++) x = t.ap(L.o[4 + j], (uint32_t)DIFF[j], x, 0.75f);
        float o[4];
        #pragma GCC unroll 4
        for (int j = 0; j < 4; j++) {
            zz[j] += a * (t.rdf(L.o[j], dd[j]) - zz[j]);
            o[j] = zz[j] * gg[j];
        }
        float s0 = o[0] + o[1], s1 = o[0] - o[1], s2 = o[2] + o[3], s3 = o[2] - o[3];   /* Hadamard, / 2 */
        t.wr(L.o[0], x + 0.5f * (s0 + s2));
        t.wr(L.o[1], x + 0.5f * (s1 + s3));
        t.wr(L.o[2], x + 0.5f * (s0 - s2));
        t.wr(L.o[3], x + 0.5f * (s1 - s3));
        t.step();
        #pragma GCC unroll 4
        for (int j = 0; j < 4; j++) z[j] = zz[j];
        return (zz[0] - zz[1] + zz[2] - zz[3]) * 0.8f;
    }
    void run(const float *x, float *y, int n)
    {
        float w[os::MAX_BLOCK];
        for (int i = 0; i < n; i++) {                            /* the gain pot (with its Bright bleed) into V1 */
            float k = frac(i);
            float a = pot.at(k), v = x[i];
            if (BRIGHT) v += BRIGHT_G * (1.0f - a) * bright_hp.hp(x[i]);
            w[i] = pre_hp.hp(v) * a * v1_gain;
        }
        const float off = v1_off;
        up1.run(w, n, [off](float v) { return lopsided(v, V1_V, V1_BIAS, off); });
        for (int i = 0; i < n; i++) {                            /* the tone stack, V2, the reverb into the mix */
            float k = frac(i);
            float v = dc1.tick(w[i]);
            float lows = lo_f.tick(v), upto = hi_f.tick(v);          /* upto: everything below 2 kHz */
            float s = gl.at(k) * lows + gm.at(k) * (upto - lows) + gh.at(k) * (v - upto);
            s = V2_V * os::sat(s * v2_g * (1.0f / V2_V));
            w[i] = s + rv.at(k) * out_lp.tick(spring(s, k));
        }
        up2.run(w, n, [](float v) { return POWER_V * os::sat(v * (1.0f / POWER_V)); });   /* the power amp */
        for (int i = 0; i < n; i++) {                            /* the speaker (optional), then the Level */
            float k = frac(i);
            float s = dc2.tick(w[i]);
            if (CAB_SIM) {
                float band = pres_hi.tick(s) - pres_lo.tick(s);
                s += CAB_LOW_G * cab_low.tick(s) + PRES_G * PRES_NORM * band;
                s = cab_lp2.tick(cab_lp1.tick(s));
            }
            y[i] = s * out.at(k);
        }
    }
};
OS_EFFECT(ComboDeluxe65)
