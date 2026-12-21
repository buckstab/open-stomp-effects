/* Oceans 11: eleven reverb types in one effect, after the Electro-Harmonix Oceans 11 (a Reverb Type knob, Time, Tone,
 * FX Level, a Mode button, an Infinite switch and a "Secondary" knob mode for hidden parameters). EHX describes the
 * eleven types and the controls (ehx.com/products/oceans-11) but publishes no algorithms, so each type is built from
 * that description, on the SDK's usual reverb core, as in the Slo and the Caverns: four all-pass diffusers, then a
 * 4-line feedback delay network (Hadamard mixing) with a low-pass in the loop. Full scale is 1.0. Like them it
 * returns only what it adds to the dry signal, which the host passes by itself, so a type that changes the dry
 * signal (Trem, Swell) returns the difference. Mono, as the pedal is.
 *
 * Seven knobs, the build script's limit: Type, Mode, Time, Tone, FX Level, Secondary and Infinite.
 *
 *   Type       HALL, SPRING, PLATE, REVRS, ECHO, TREM, MOD, DYNA, AUTO-INF, SHIM or POLY (below)
 *   Mode       the pedal's Mode button, which gives each type its own modes. EHX describes them for TREM (three
 *              tremolo shapes: here Sine, Triangle, Square), MOD (Chorus, Flanger, Both) and DYNA (Swell, Gate, Duck).
 *              The other types have no modes here
 *   Time       the decay time (-60 dB), 0.6 .. 12 s on the types' common scale (SPRING halves it, PLATE takes 0.8 of
 *              it; AUTO-INF is 4 .. 60 s)
 *   Tone       the reverb's low-pass, in the loop and on the output, 1 kHz .. 11 kHz (PLATE is brighter, SPRING darker)
 *   FX Level   the reverb's volume (the dry signal always passes)
 *   Infinite   the pedal's Infinite jack and held footswitch: On, the reverb already sounding holds forever and nothing
 *              new goes in (playing over it with a fresh reverb, which the pedal can do in most types, is not modeled)
 *   Secondary  the pedal's hidden parameters, behind its Secondary Knob Mode. EHX does not list them on its page, so
 *              this one knob does the most useful job for each type, as below (all this model's choices)
 *
 *   HALL      the rich, reverberant concert hall: the core as it is. Secondary: pre-delay, 0 .. 100 ms
 *   SPRING    the classic Fender 6G15: more strongly ringing diffusers (all-pass 0.75), half the decay. Secondary:
 *             pre-delay
 *   PLATE     lush and warm: dense diffusers (0.7), a brighter top. Secondary: pre-delay
 *   REVRS     the reverb fades in backwards: the reverb's own output is played back reversed in overlapping windows
 *             (two triangular grains, a half window apart). Secondary: the window, 85 .. 340 ms
 *   ECHO      a recirculating echo (45 % feedback) sent through the plate reverb, smudging the delays. Secondary: the
 *             echo time, 80 .. 800 ms (the pedal's tap tempo is not modeled)
 *   TREM      a Hall with a tremolo on both the wet and the dry (60 % deep); Mode picks the shape. Secondary: the
 *             rate, 0.5 .. 10 Hz
 *   MOD       the reverb's tails modulated; Mode: Chorus (12 ms +-3 ms), Flanger (2 ms +-1.5 ms, 50 % feedback) or
 *             both. Secondary: the rate, 0.1 .. 4 Hz
 *   DYNA      Mode: Swell (each new note starts the reverb's input and the dry from silence and swells in: attacks
 *             silenced, tails bloom), Gate (the tail passes a gate that opens when you play, and holds), Duck (the
 *             tail is pressed down while you play, and fades back when you rest). Secondary: the swell time, 0.1 .. 3 s;
 *             the gate's hold, 0.1 .. 1.5 s; the duck's release, 0.2 .. 3 s
 *   AUTO-INF  an infinite wash triggered by each note or chord: the new note is fed in for a window, the old wash
 *             is faded out fast (0.8 s decay for 150 ms) and the new one holds. Secondary: the capture window,
 *             0.15 .. 1 s
 *   SHIM      the tail goes up an octave and back into the reverb (a two-head shifter, 43 ms window). Secondary: how much,
 *             0 .. 60 %
 *   POLY      two pitch shifters on the signal before the reverb, in one of eight interval pairs (octaves up and down; a
 *             fifth and an octave; a fourth up and a fifth down; a third and a fifth; two octaves down; a tritone pair;
 *             and two dissonant pairs). Secondary: which pair
 *
 * Not modeled: the Tails switch (the host rings the tail out), the buffered bypass and the LED. Every range, time and
 * level here is this model's choice. Memory: the network and diffusers in one ring of 16,384 samples; the pre-delay,
 * echo and modulation lines; REVRS's 32,768-sample buffer; the shifters' rings. */
#pragma once
#include "os/osfx.h"

namespace oc11 {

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

} // namespace oc11

struct Oceans11 : os::Effect<Oceans11> {
    static constexpr os::Info info = os::Info{"Oceans 11", os::Kind::Reverb}.id("lib.oceans11").author("Open Stomp")
                                         .ring_out();
    static constexpr const char *TYPES[11] = {"Hall", "Spring", "Plate", "Revrs", "Echo", "Trem", "Mod", "Dyna",
                                              "Auto-Inf", "Shim", "Poly"};
    static constexpr const char *MODES[3] = {"1", "2", "3"};
    static constexpr const char *ONOFF[2] = {"Off", "On"};
    os::Knob type{"Type", TYPES, 11, 0};
    os::Knob mode{"Mode", MODES, 3, 0};
    os::Knob time{"Time", 0.0f, 1.0f, 0.5f};
    os::Knob tone{"Tone", 0.0f, 1.0f, 0.5f};
    os::Knob fx_level{"FX Level", 0.0f, 1.0f, 0.4f, os::Unit::Percent};
    os::Knob secondary{"Secondary", 0.0f, 1.0f, 0.5f};
    os::Knob infinite{"Infinite", ONOFF, 2, 0};

    static constexpr int LINES[4] = {1327, 1699, 2113, 2539}, DIFF[4] = {113, 211, 337, 479};
    static constexpr int MOD = 6, ROOM = 2 * MOD + 4;                    /* the gentle wobble, each way; the lines' room */
    static constexpr int SIZES[8] = {LINES[0] + ROOM, LINES[1] + ROOM, LINES[2] + ROOM, LINES[3] + ROOM, DIFF[0], DIFF[1],
                                     DIFF[2], DIFF[3]};
    static constexpr oc11::Layout<8> L = oc11::lay(SIZES, 0);
    static_assert(L.o[7] + DIFF[3] + 2 <= 16384, "the ring holds every line");
    static constexpr float DECAY_MIN = 0.6f, DECAY_MAX = 12.0f;          /* seconds */
    static constexpr float AUTO_MIN = 4.0f, AUTO_MAX = 60.0f;
    static constexpr float INF_T60 = 600.0f, FAST_T60 = 0.8f;
    static constexpr float TONE_LO_HZ = 1000.0f, TONE_OCT = 3.5f;
    static constexpr float TONE_OFFSET_OCT[11] = {0.0f, -0.3f, 0.6f, 0, 0, 0, 0, 0, 0, 0, 0};
    static constexpr float WET = 1.2f;
    static constexpr float PRE_MAX_MS = 100.0f;
    static constexpr uint32_t RB = 32768, RB_MASK = RB - 1;              /* REVRS's buffer */
    static constexpr int RW_MIN = 4096, RW_MAX = 16384;
    static constexpr float ECHO_FB = 0.45f;
    static constexpr float TREM_DEPTH = 0.6f;
    static constexpr float ONSET_THR = 0.003f, GATE_THR = 0.01f, DUCK_SENS = 4.0f, DUCK_DEPTH = 0.85f;
    static constexpr float SHIMMER_HZ = 3000.0f;
    /* POLY's eight interval pairs, in cents */
    static constexpr float POLY[8][2] = {{1200.0f, -1200.0f}, {700.0f, 1200.0f}, {500.0f, -700.0f}, {400.0f, 700.0f},
                                         {-1200.0f, -2400.0f}, {600.0f, -600.0f}, {100.0f, 1300.0f}, {200.0f, -1000.0f}};

    oc11::Tank<16384> t;
    os::DelayLine pre, echo, mc, mf;
    os::Ring in_ring, sh_ring;
    os::Shifter up, pa, pb;
    os::Envelope fast, slow;
    os::LowPass1 out_lp, shimmer_lp;
    os::HighPass1 low_cut;
    float *rb = nullptr;
    float g[4] = {}, z[4] = {}, m0[4] = {}, m1[4] = {};                  /* line gains, damping; wobble at block ends */
    float ph = 0.0f, damp = 0.5f, ap_g = 0.65f;
    os::Smooth t60;
    int type_idx = 0, mode_idx = 0;
    bool inf_on = false;
    float decay_s = 3.0f, pre_d = 2.0f, echo_d = 0.0f, shim = 0.0f;
    float tr_ph = 0.0f, tr_inc = 0.0f, mod_ph = 0.0f, mod_inc = 0.0f, fb_state = 0.0f;
    float swell = 1.0f, swell_step = 0.0f, gg = 0.0f, dg = 1.0f, k_duck_up = 0.0f, k_duck_down = 0.0f;
    float k_gate = 0.0f, k_gate_dn = 0.0f;                                /* the gate's speeds, open and shut */
    int hold_off = 0, hold_n = 0, gate_left = 0, cap_n = 0, cap_left = 0, fast_left = 0, fast_n = 0, hold_onset = 0;
    int rw = RW_MAX, gc[2] = {0, RW_MAX / 2}, gs[2] = {0, 0};
    uint32_t wp = 0;
    float inv_rw = 1.0f / (float)RW_MAX;

    static float tri(float p) { return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; }      /* -1 to 1 */
    static float smooth(float v) { return v * (1.5f - 0.5f * v * v); }                       /* a triangle made round */
    float msec(float v) { return v * 0.001f * fs(); }                    /* milliseconds in samples */

    void init(os::Host &h)
    {
        t.init(h);
        pre.init(h, (int)(0.11f * fs()) + 8);
        echo.init(h, (int)(0.85f * fs()) + 8);
        mc.init(h, (int)(0.03f * fs()) + 8);
        mf.init(h, (int)(0.03f * fs()) + 8);
        in_ring.init(h, 4096);
        sh_ring.init(h, 4096);
        up.set(2.0f, 2048.0f);
        pa.set(1.0f, 2048.0f);
        pb.set(1.0f, 2048.0f);
        rb = h.alloc(RB);
        fast.set(0.3f, 30.0f, fs());
        slow.set(20.0f, 300.0f, fs());
        shimmer_lp.set(SHIMMER_HZ, fs());
        low_cut.set(30.0f, fs());
        k_gate = 1.0f / (1.0f + 0.002f * fs());                          /* opens in 2 ms ... */
        k_gate_dn = 1.0f / (1.0f + 0.04f * fs());                        /* ... shuts in 40 ms */
        k_duck_down = 1.0f / (1.0f + 0.01f * fs());
        hold_onset = (int)(0.25f * fs());
        fast_n = (int)(0.15f * fs());
    }
    void reset()
    {
        t.clear();
        pre.clear(); echo.clear(); mc.clear(); mf.clear();
        in_ring.clear(); sh_ring.clear();
        if (rb) for (uint32_t i = 0; i < RB; i++) rb[i] = 0.0f;
        for (int j = 0; j < 4; j++) z[j] = 0.0f;
        out_lp.reset(); shimmer_lp.reset(); low_cut.reset();
        fast.env = slow.env = 0.0f;
        swell = 1.0f; gg = 0.0f; dg = 1.0f; fb_state = 0.0f;
        hold_off = gate_left = cap_left = fast_left = 0;
    }
    void knobs_changed()
    {
        int ty = type_idx = type.index();
        mode_idx = mode.index();
        inf_on = infinite.index() != 0;
        /* the reverb's colour */
        float oct = TONE_OCT * os::lin(tone, 0.0f, 1.0f) + TONE_OFFSET_OCT[ty];
        os::LowPass1 lp;
        lp.set(os::clamp(TONE_LO_HZ * os::exp2(oct), 20.0f, 0.45f * fs()), fs());
        damp = lp.a;
        out_lp.a = lp.a;
        ap_g = ty == 1 ? 0.75f : ty == 2 ? 0.7f : 0.65f;
        float scale = ty == 1 ? 0.5f : ty == 2 ? 0.8f : 1.0f;
        decay_s = (ty == 8 ? os::exp_map(time, AUTO_MIN, AUTO_MAX) : os::exp_map(time, DECAY_MIN, DECAY_MAX)) * scale;
        /* the Secondary knob, for each type */
        float sec = os::lin(secondary, 0.0f, 1.0f);
        if (ty <= 2) {
            pre_d = os::clamp(sec * PRE_MAX_MS * 0.001f * fs(), 2.0f, 0.1f * fs());
        } else if (ty == 3) {
            rw = RW_MIN + (int)(sec * (float)(RW_MAX - RW_MIN));
            inv_rw = 1.0f / (float)rw;
            gc[0] = 0; gc[1] = rw / 2; gs[0] = gs[1] = (int)wp;
        } else if (ty == 4) {
            echo_d = msec(80.0f + sec * 720.0f);
        } else if (ty == 5) {
            tr_inc = os::exp_map(secondary, 0.5f, 10.0f) / fs();
        } else if (ty == 6) {
            mod_inc = os::exp_map(secondary, 0.1f, 4.0f) / fs();
        } else if (ty == 7) {
            swell_step = 1.0f / (os::exp_map(secondary, 0.1f, 3.0f) * fs());
            hold_n = (int)(os::exp_map(secondary, 0.1f, 1.5f) * fs());
            k_duck_up = 1.0f / (1.0f + os::exp_map(secondary, 0.2f, 3.0f) * fs());
        } else if (ty == 8) {
            cap_n = (int)(os::exp_map(secondary, 0.15f, 1.0f) * fs());
        } else if (ty == 9) {
            shim = sec * 0.6f;
        } else if (ty == 10) {
            int i = (int)(sec * 8.0f);
            i = i > 7 ? 7 : i;
            pa.set(os::exp2(POLY[i][0] * (1.0f / 1200.0f)), 2048.0f);
            pb.set(os::exp2(POLY[i][1] * (1.0f / 1200.0f)), 2048.0f);
        }
    }
    void block()
    {
        float tgt = inf_on ? INF_T60 : (type_idx == 8 && fast_left > 0) ? FAST_T60 : decay_s;
        t60.to(tgt);
        t60.glide(glide_k());
        for (int j = 0; j < 4; j++) g[j] = os::decay_gain(LINES[j] + MOD, t60, fs());
        for (int j = 0; j < 4; j++) {
            m0[j] = m1[j];
            float p = ph + 0.25f * (float)j;
            m1[j] = (float)(LINES[j] + MOD + 2) + (float)MOD * os::cos(os::two_pi * (p >= 1.0f ? p - 1.0f : p));
        }
        ph += 0.4f * (float)n() / fs();
        if (ph >= 1.0f) ph -= 1.0f;
    }
    float reverse(float w)                                               /* REVRS: the wet, played back reversed */
    {
        rb[wp & RB_MASK] = w;
        wp++;
        float out = 0.0f;
        for (int k = 0; k < 2; k++) {
            if (gc[k] >= rw) { gc[k] = 0; gs[k] = (int)wp; }
            float p = (float)gc[k] * inv_rw;
            float win = p < 0.5f ? 2.0f * p : 2.0f - 2.0f * p;           /* a triangle: two, a half apart, add to 1 */
            out += rb[(uint32_t)(gs[k] - 1 - gc[k]) & RB_MASK] * win;
            gc[k]++;
        }
        return out;
    }
    float sample(float in)
    {
        const int ty = type_idx;
        float x = low_cut.tick(in);
        float f = fast.tick(x), s = slow.tick(x);
        bool onset = hold_off == 0 && f > ONSET_THR && f > 2.0f * s;
        if (hold_off > 0) hold_off--;
        float feed = x, dry_d = 0.0f;
        if (ty <= 2) {                                                   /* HALL, SPRING, PLATE: with a pre-delay */
            pre.in(x);
            feed = pre.tapf(pre_d);
        } else if (ty == 4) {                                            /* ECHO: the echoes go to the plate */
            float e = echo.tapf(echo_d);
            echo.in(x + ECHO_FB * e);
            feed = e + 0.4f * x;
        } else if (ty == 7 && mode_idx == 0) {                           /* DYNA Swell: each note swells in */
            if (onset) { swell = 0.0f; hold_off = hold_onset; }
            swell += swell_step;
            swell = swell > 1.0f ? 1.0f : swell;
            float sq = swell * swell;
            feed = x * sq;
            dry_d = sq - 1.0f;
        } else if (ty == 8) {                                            /* AUTO-INF: a wash for each note */
            if (onset) { cap_left = cap_n; fast_left = fast_n; hold_off = hold_onset; }
            if (cap_left > 0) cap_left--; else feed = 0.0f;
            if (fast_left > 0) fast_left--;
        } else if (ty == 9) {                                            /* SHIM: the tail, up an octave, into it */
            feed = x + shim * up.tick(sh_ring);
        } else if (ty == 10) {                                           /* POLY: two shifts before the reverb */
            in_ring.push(x);
            feed = (pa.tick(in_ring) + pb.tick(in_ring)) * 0.70710678f;
        }
        if (inf_on) feed = 0.0f;
        float l, r;
        reverb(feed, l, r);
        float w = out_lp.tick(l);
        if (ty == 9) sh_ring.push(shimmer_lp.tick(w));
        if (ty == 3) {
            w = reverse(w);
        } else if (ty == 5) {                                            /* TREM: on the wet and the dry */
            tr_ph += tr_inc;
            if (tr_ph >= 1.0f) tr_ph -= 1.0f;
            float lfo = smooth(tri(tr_ph));
            float u = mode_idx == 0 ? 0.5f + 0.5f * lfo                  /* sine */
                    : mode_idx == 1 ? 0.5f + 0.5f * tri(tr_ph)           /* triangle */
                                    : 0.5f + 0.5f * os::sat(4.0f * lfo); /* square, softly */
            float gn = 1.0f - TREM_DEPTH * u;
            w *= gn;
            dry_d = gn - 1.0f;
        } else if (ty == 6) {                                            /* MOD: chorus, flanger, or both */
            mod_ph += mod_inc;
            if (mod_ph >= 1.0f) mod_ph -= 1.0f;
            float lfo = smooth(tri(mod_ph));
            if (mode_idx != 1) {
                mc.in(w);
                w = 0.5f * w + 0.5f * mc.tapf(msec(12.0f + 3.0f * lfo));
            }
            if (mode_idx != 0) {
                mf.in(w + 0.5f * fb_state);
                fb_state = mf.tapf(msec(2.0f + 1.5f * lfo));
                w = 0.5f * (w + fb_state);
            }
        } else if (ty == 7 && mode_idx == 1) {                           /* DYNA Gate */
            if (f > GATE_THR) gate_left = hold_n;
            float target = gate_left > 0 ? 1.0f : 0.0f;
            if (gate_left > 0) gate_left--;
            gg += (target - gg) * (target > gg ? k_gate : k_gate_dn);
            w *= gg;
        } else if (ty == 7 && mode_idx == 2) {                           /* DYNA Duck */
            float e = f * DUCK_SENS;
            e = e > 1.0f ? 1.0f : e;
            float target = 1.0f - DUCK_DEPTH * e;
            dg += (target - dg) * (target < dg ? k_duck_down : k_duck_up);
            w *= dg;
        }
        return w * (ramp(fx_level) * WET) + dry_d * in;
    }
    void reverb(float in, float &l, float &r)                           /* the reverb core: its two outputs */
    {
        /* (members into locals first: after a write to a line the compiler would read them again) */
        float f = frac(), a = damp, x = in * 0.5f, ag = ap_g, zz[4], gg4[4], dd[4];
        #pragma GCC unroll 4
        for (int j = 0; j < 4; j++) { zz[j] = z[j]; gg4[j] = g[j]; dd[j] = m0[j] + (m1[j] - m0[j]) * f; }
        #pragma GCC unroll 4
        for (int j = 0; j < 4; j++) x = t.ap(L.o[4 + j], (uint32_t)DIFF[j], x, ag);
        float o[4];
        #pragma GCC unroll 4
        for (int j = 0; j < 4; j++) {
            zz[j] += a * (t.rdf(L.o[j], dd[j]) - zz[j]);
            o[j] = zz[j] * gg4[j];
        }
        float s0 = o[0] + o[1], s1 = o[0] - o[1], s2 = o[2] + o[3], s3 = o[2] - o[3];   /* Hadamard, / 2 */
        t.wr(L.o[0], x + 0.5f * (s0 + s2));
        t.wr(L.o[1], x + 0.5f * (s1 + s3));
        t.wr(L.o[2], x + 0.5f * (s0 - s2));
        t.wr(L.o[3], x + 0.5f * (s1 - s3));
        t.step();
        #pragma GCC unroll 4
        for (int j = 0; j < 4; j++) z[j] = zz[j];
        l = (zz[0] - zz[1] + zz[2] - zz[3]) * 0.8f;
        r = (zz[0] + zz[1] - zz[2] - zz[3]) * 0.8f;
    }
};
OS_EFFECT(Oceans11)
