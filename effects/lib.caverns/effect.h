/* Caverns: a tape-style delay into a three-mode reverb, after the Keeley Caverns Delay Reverb V2. Keeley publishes no
 * schematic or algorithm, so this is built from what the pedal is documented to do, not from its code. Full scale is
 * 1.0. It returns only what it adds (the repeats and the reverb); the dry signal passes by itself, as in the Duck
 * Delay and the Slo. Set either Blend to zero and the other runs alone, as with the pedal's two footswitches.
 *
 * Delay (Keeley's "Magnetic Echo", an emulation of a tape delay): one line, 30 to 650 ms, its repeats fed back
 * through a warm roll-off (two one-pole low-passes at 4.5 kHz) and a low cut (40 Hz), and a soft ceiling at full
 * scale (os::sat) so the loop saturates like tape rather than blowing up. Time glides to its new value over a quarter
 * of a second, so turning it bends the repeats' pitch.
 *   Time      30 .. 650 ms
 *   Repeats   0 to 105 % feedback (self-oscillation at the top)
 *   Blend     the repeats' level
 *   Rate      the wow's speed, 0.1 .. 6 Hz: one knob for the whole pedal, shared with the reverb's (below)
 *   (Mod)     the pedal's 3-way Mod switch is not a knob here (see the note at the end): it is fixed at Light, wow and
 *             flutter on the delay time of +-0.3 % of it, and a 6.5 Hz flutter a fifth as deep
 *
 * Reverb (fed the dry signal and the repeats together, so the repeats echo into the room): four all-pass diffusers,
 * then a 4-line feedback delay network (Hadamard mixing) whose lines are 28 .. 53 ms long, each with a low-pass in
 * the loop. The mode switch:
 *   Spring    the classic blackface spring: more strongly ringing diffusers (all-pass 0.75, not 0.65), half the decay,
 *             and the pedal's Fender-style tremolo over the reverb: its Rate is the tremolo's speed, 0.1 .. 6 Hz,
 *             down to 60 % of the level
 *   Shimmer   the reverb's own tail goes up an octave and back into it (a two-head shifter, 43 ms window, low-passed
 *             at 3 kHz, at 40 % of its level), so the tail climbs. Its Rate is not described; here it is the speed of
 *             the lines' slight wobble
 *   Modulated the lines wobble hard, +-24 samples each way, a quarter turn apart: a choral, swimming reverb. Its Rate is the
 *             wobble's speed
 *   Decay     the decay time (-60 dB), 0.5 .. 12 s (Spring: halved)
 *   Blend     the reverb's level (Reverb Blend)
 *   (Warmth)  the pedal's Warmth is not a knob here (see the note at the end): the low-passes, in the loop and on the
 *             output, are fixed at 3.5 kHz
 *
 * Spring is an approximation: a real spring's dispersion is not modeled. The delay and reverb ranges, the roll-offs,
 * the modulation depths, the shimmer's level and the meaning of Rate in Shimmer are this model's choices. Not
 * modeled: the pedal's Trails/true bypass switch and its two-pedal switching mode. Memory: the reverb's network and
 * diffusers in one ring of 16,384 samples, the delay's line, and the shimmer's. Stereo: fed the mix of both sides;
 * the right side is another orthogonal mix of the four lines, and the delay is the same on both (a mono block: the
 * left alone).
 *
 * Seven knobs, because the build script allows no more: Time, Repeats, Delay Blend, Decay, Reverb Blend, Reverb Mode
 * and one Rate. The pedal's ten controls are cut down by sharing the two Rate knobs (the delay's wow and the
 * reverb's tremolo or wobble speed now move together), fixing the Mod switch at Light and fixing Warmth at 3.5 kHz.
 * Those three are the constants WOW, WARMTH and the one Rate knob below; change them to taste. */
#pragma once
#include "os/osfx.h"

namespace caverns {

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

} // namespace caverns

struct Caverns : os::Effect<Caverns> {
    static constexpr os::Info info = os::Info{"Caverns", os::Kind::Delay}.id("lib.caverns").author("Open Stomp")
                                         .ring_out().stereo();
    static constexpr const char *RMODES[3] = {"Spring", "Shimmer", "Modulated"};

    os::Knob time{"Time", 30.0f, 650.0f, 300.0f, os::Unit::ms, os::Taper::Log, os::Glide::None};
    os::Knob repeats{"Repeats", 0.0f, 1.0f, 0.35f, os::Unit::Percent};
    os::Knob delay_blend{"Delay Blend", 0.0f, 1.0f, 0.4f, os::Unit::Percent};
    os::Knob decay{"Decay", 0.0f, 1.0f, 0.5f};
    os::Knob reverb_blend{"Reverb Blend", 0.0f, 1.0f, 0.4f, os::Unit::Percent};
    os::Knob reverb_mode{"Reverb Mode", RMODES, 3, 0};
    os::Knob rate{"Rate", 0.1f, 6.0f, 1.0f, os::Unit::Hz, os::Taper::Log};   /* the delay's wow; the reverb's tremolo or wobble */

    /* the delay */
    static constexpr float REPEATS_MAX = 1.05f;                          /* the feedback gain at Repeats full */
    static constexpr float TAPE_HZ = 4500.0f, LOCUT_HZ = 40.0f;
    static constexpr float SOFT = 1.0f;                                  /* full scale: where the loop's feedback flattens */
    static constexpr float WOW = 0.003f;                                 /* the Mod switch, fixed at Light: a fraction of the delay */
    static constexpr float FLUTTER_HZ = 6.5f, FLUTTER_RATIO = 0.2f;
    /* the reverb */
    static constexpr int LINES[4] = {1327, 1699, 2113, 2539}, DIFF[4] = {113, 211, 337, 479};
    static constexpr int MOD = 24, SMALL = 6, ROOM = 2 * MOD + 4;        /* the deepest wobble, each way; the gentle one; the lines' room */
    static constexpr int SIZES[8] = {LINES[0] + ROOM, LINES[1] + ROOM, LINES[2] + ROOM, LINES[3] + ROOM, DIFF[0], DIFF[1],
                                     DIFF[2], DIFF[3]};
    static constexpr caverns::Layout<8> L = caverns::lay(SIZES, 0);
    static_assert(L.o[7] + DIFF[3] + 2 <= 16384, "the ring holds every line");
    static constexpr float DECAY_MIN = 0.5f, DECAY_MAX = 12.0f;          /* seconds */
    static constexpr float WARM_HZ = 8000.0f, WARM_OCT = 3.0f;           /* 8 kHz .. 1 kHz, as Warmth goes 0 .. 1 */
    static constexpr float WARMTH = 0.4f;                                /* Warmth, fixed: 3.5 kHz */
    static constexpr float SHIMMER = 0.4f, SHIMMER_HZ = 3000.0f;
    static constexpr float TREM_DEPTH = 0.4f;                            /* Spring: the tremolo takes the level down to 60 % */
    static constexpr float WOBBLE_SPRING_HZ = 0.4f;

    caverns::Tank<16384> t;
    os::DelayLine dline;
    os::Ring up_line;
    os::Shifter up;
    os::LowPass1 tape1, tape2, tape_lo, shimmer_lp, out_l, out_r;
    os::HighPass1 low_cut;
    float g[4] = {}, z[4] = {}, m0[4] = {}, m1[4] = {};                  /* line gains, damping; wobble at block ends */
    float d = -1.0f, target = 0.0f, glide = 0.0f;                        /* the delay in samples now, its target, its speed */
    float wow_ph = 0.0f, wow_inc = 0.0f, flutter_ph = 0.0f, flutter_inc = 0.0f;
    float ph = 0.0f, trem_ph = 0.0f, trem_inc = 0.0f;                    /* the lines' wobble, and the spring's tremolo */
    float damp = 0.5f, ap_g = 0.65f, wobble_depth = (float)SMALL;
    int rmode = 0;
    os::Smooth t60;

    static float tri(float p) { return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; }      /* -1 to 1 */
    static float smooth(float v) { return v * (1.5f - 0.5f * v * v); }                       /* a triangle made round */

    void init(os::Host &h)
    {
        t.init(h);
        dline.init(h, (int)(0.7f * fs()) + 8);                  /* 700 ms: 650, and the modulation's swing */
        up_line.init(h, 4096);
        up.set(2.0f, 2048.0f);
        tape1.set(TAPE_HZ, fs());
        tape2.set(TAPE_HZ, fs());
        tape_lo.set(LOCUT_HZ, fs());
        shimmer_lp.set(SHIMMER_HZ, fs());
        low_cut.set(30.0f, fs());
        glide = 1.0f / (0.25f * fs());
        flutter_inc = FLUTTER_HZ / fs();
    }
    void reset()
    {
        t.clear();
        up_line.clear();
        for (int j = 0; j < 4; j++) z[j] = 0.0f;
        tape1.reset(); tape2.reset(); tape_lo.reset(); shimmer_lp.reset(); out_l.reset(); out_r.reset(); low_cut.reset();
    }
    void knobs_changed()
    {
        rmode = reverb_mode.index();
        os::LowPass1 lp;
        lp.set(WARM_HZ * os::exp2(-WARM_OCT * WARMTH), fs());
        damp = lp.a;
        out_l.a = out_r.a = lp.a;
        ap_g = rmode == 0 ? 0.75f : 0.65f;
        wobble_depth = rmode == 2 ? (float)MOD : (float)SMALL;
    }
    void block()
    {
        float ms = time;
        target = ms * 0.001f * fs();
        if (d < 0.0f) d = target;
        float rr = rate;
        wow_inc = rr / fs();
        trem_inc = rr / fs();
        t60.to(os::exp_map(decay, DECAY_MIN, DECAY_MAX) * (rmode == 0 ? 0.5f : 1.0f));
        t60.glide(glide_k());
        for (int j = 0; j < 4; j++) g[j] = os::decay_gain(LINES[j] + MOD, t60, fs());
        for (int j = 0; j < 4; j++) {
            m0[j] = m1[j];
            float p = ph + 0.25f * (float)j;
            m1[j] = (float)(LINES[j] + MOD + 2)
                  + wobble_depth * os::cos(os::two_pi * (p >= 1.0f ? p - 1.0f : p));
        }
        ph += (rmode == 0 ? WOBBLE_SPRING_HZ : rr) * (float)n() / fs();
        if (ph >= 1.0f) ph -= 1.0f;
    }
    /* one sample in; the delay's repeats and the reverb's two outputs (all already at their Blend) */
    void process(float in, float &l, float &r)
    {
        float fb = REPEATS_MAX * ramp(repeats), db = ramp(delay_blend), rb = ramp(reverb_blend);
        d += (target - d) * glide;
        wow_ph += wow_inc;
        if (wow_ph >= 1.0f) wow_ph -= 1.0f;
        flutter_ph += flutter_inc;
        if (flutter_ph >= 1.0f) flutter_ph -= 1.0f;
        float mod = WOW * (smooth(tri(wow_ph)) + FLUTTER_RATIO * smooth(tri(flutter_ph)));
        float repeat = tape2.tick(tape1.tick(dline.tapf(d * (1.0f + mod))));
        dline.in(SOFT * os::sat((in + fb * tape_lo.hp(repeat)) * (1.0f / SOFT)));
        float echo = repeat * db;
        /* the reverb hears the dry signal and the repeats */
        float x = low_cut.tick(in + echo);
        float rl, rr;
        if (rmode == 1) {                                               /* Shimmer: its own tail, up an octave */
            x += SHIMMER * up.tick(up_line);
            reverb(x, rl, rr);
            up_line.push(shimmer_lp.tick(0.5f * (rl + rr)));
        } else {
            reverb(x, rl, rr);
        }
        rl = out_l.tick(rl);
        rr = out_r.tick(rr);
        if (rmode == 0) {                                               /* Spring: the Fender tremolo */
            trem_ph += trem_inc;
            if (trem_ph >= 1.0f) trem_ph -= 1.0f;
            float tg = 1.0f - TREM_DEPTH * (0.5f + 0.5f * smooth(tri(trem_ph)));
            rl *= tg;
            rr *= tg;
        }
        l = echo + rl * rb;
        r = echo + rr * rb;
    }
    float sample(float in)
    {
        float l, r;
        process(in, l, r);
        return l;
    }
    void sample(float &left, float &right)
    {
        float l, r;
        process(0.5f * (left + right), l, r);
        left = l;
        right = r;
    }
    void reverb(float in, float &l, float &r)                           /* the reverb: its two outputs */
    {
        /* (members into locals first: after a write to a line the compiler would read them again) */
        float f = frac(), a = damp, x = in * 0.5f, ag = ap_g, zz[4], gg[4], dd[4];
        #pragma GCC unroll 4
        for (int j = 0; j < 4; j++) { zz[j] = z[j]; gg[j] = g[j]; dd[j] = m0[j] + (m1[j] - m0[j]) * f; }
        #pragma GCC unroll 4
        for (int j = 0; j < 4; j++) x = t.ap(L.o[4 + j], (uint32_t)DIFF[j], x, ag);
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
        l = (zz[0] - zz[1] + zz[2] - zz[3]) * 0.8f;
        r = (zz[0] + zz[1] - zz[2] - zz[3]) * 0.8f;
    }
};
OS_EFFECT(Caverns)
