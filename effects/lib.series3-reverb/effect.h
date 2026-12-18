/* Series 3 Reverb: a plain, flexible digital reverb from a tiny room to a huge wash, after the JHS 3 Series Reverb (Verb,
 * EQ and Decay, and a Pre-Delay switch). JHS publishes no algorithm, so this is built from what the pedal is
 * documented to do, not from its code: a simple reverb that stays out of the way of the dry sound. Its core is the
 * SDK's usual one, as in the Slo: four all-pass diffusers (so the sound is dense from the first echo), then a 4-line
 * feedback delay network (Hadamard mixing) whose lines are 23 .. 42 ms long, each with a low-pass in the loop.
 *
 *   Decay    the decay time (-60 dB), 0.3 .. 12 s: from a small room to a long wash
 *   EQ       from dark to bright: the low-passes' corner, in the loop and on the output, 1 kHz .. 11 kHz
 *   Verb     the reverb's level (the dry signal always passes)
 *   Pre-Delay  the switch: Off, the reverb starts at once; On, it starts 50 ms after the note, so the pick's attack
 *              stays clear of the wash
 *
 * The four lines wobble a little, +-6 samples at 0.4 Hz a quarter turn apart, which no one hears as vibrato but which
 * stops a short room from ringing at its modes. (JHS does not say the pedal modulates; this is the model's own,
 * and the fixed depth and rate, the line lengths, the ranges and the 50 ms are the model's choices.)
 *
 * Memory: the network and diffusers in one ring of 8,192 samples, addressed from a pointer that steps back a sample
 * each sample; the pre-delay's line. Stereo: fed the mix of both sides; the right side is another orthogonal mix
 * of the four lines (a mono block: the left alone). The pedal itself is mono. */
#pragma once
#include "os/osfx.h"

namespace series3 {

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

} // namespace series3

struct Series3Reverb : os::Effect<Series3Reverb> {
    static constexpr os::Info info = os::Info{"Series 3 Reverb", os::Kind::Reverb}.id("lib.series3-reverb")
                                         .author("Open Stomp").ring_out().stereo();
    static constexpr const char *ONOFF[2] = {"Off", "On"};
    os::Knob verb{"Verb", 0.0f, 1.0f, 0.4f, os::Unit::Percent};
    os::Knob eq{"EQ", 0.0f, 1.0f, 0.5f};
    os::Knob decay{"Decay", 0.0f, 1.0f, 0.5f};
    os::Knob predelay{"Pre-Delay", ONOFF, 2, 0};

    static constexpr int LINES[4] = {1103, 1327, 1669, 1999}, DIFF[4] = {113, 211, 337, 479};
    static constexpr int MOD = 6, ROOM = 2 * MOD + 4;                   /* the wobble, each way; the lines' room */
    static constexpr int SIZES[8] = {LINES[0] + ROOM, LINES[1] + ROOM, LINES[2] + ROOM, LINES[3] + ROOM, DIFF[0], DIFF[1],
                                     DIFF[2], DIFF[3]};
    static constexpr series3::Layout<8> L = series3::lay(SIZES, 0);
    static_assert(L.o[7] + DIFF[3] + 2 <= 8192, "the ring holds every line");
    static constexpr float DECAY_MIN = 0.3f, DECAY_MAX = 12.0f;          /* seconds */
    static constexpr float EQ_LO_HZ = 1000.0f, EQ_OCT = 3.5f;            /* 1 kHz .. 11.3 kHz */
    static constexpr float PRE_MS = 50.0f;
    static constexpr float MOD_HZ = 0.4f;
    static constexpr float WET = 1.0f;                                   /* the output's level, not matched to anything */

    series3::Tank<8192> t;
    os::Ring pre;
    os::LowPass1 out_l, out_r;
    os::HighPass1 low_cut;
    float g[4] = {}, z[4] = {}, m0[4] = {}, m1[4] = {};                 /* line gains, damping; wobble at block ends */
    float ph = 0.0f, damp = 0.5f, pre_d = 2.0f;
    os::Smooth t60;

    void init(os::Host &h)
    {
        t.init(h);
        pre.init(h, 4096);
        low_cut.set(30.0f, fs());
    }
    void reset()
    {
        t.clear();
        pre.clear();
        for (int j = 0; j < 4; j++) z[j] = 0.0f;
        out_l.reset();
        out_r.reset();
        low_cut.reset();
    }
    void knobs_changed()
    {
        os::LowPass1 lp;
        lp.set(EQ_LO_HZ * os::exp2(EQ_OCT * eq), fs());
        damp = lp.a;
        out_l.a = out_r.a = lp.a;
        pre_d = predelay.index() ? os::clamp(PRE_MS * 0.001f * fs(), 2.0f, 4000.0f) : 2.0f;
    }
    void block()
    {
        t60.to(os::exp_map(decay, DECAY_MIN, DECAY_MAX));
        t60.glide(glide_k());
        for (int j = 0; j < 4; j++) g[j] = os::decay_gain(LINES[j] + MOD, t60, fs());
        for (int j = 0; j < 4; j++) {
            m0[j] = m1[j];
            float p = ph + 0.25f * (float)j;
            m1[j] = (float)(LINES[j] + MOD + 2) + (float)MOD * os::cos(os::two_pi * (p >= 1.0f ? p - 1.0f : p));
        }
        ph += MOD_HZ * (float)n() / fs();
        if (ph >= 1.0f) ph -= 1.0f;
    }
    float feed(float in)                                                /* what goes into the reverb: pre-delayed */
    {
        pre.push(low_cut.tick(in));
        return pre.read(pre_d);
    }
    float sample(float in)
    {
        float level = ramp(verb) * WET, l, r;
        tick(feed(in), l, r);
        return out_l.tick(l) * level;
    }
    void sample(float &left, float &right)
    {
        float level = ramp(verb) * WET, l, r;
        tick(feed(0.5f * (left + right)), l, r);
        left = out_l.tick(l) * level;
        right = out_r.tick(r) * level;
    }
    void tick(float in, float &l, float &r)                             /* the reverb: its two outputs */
    {
        /* (members into locals first: after a write to a line the compiler would read them again) */
        float f = frac(), a = damp, x = in * 0.5f, zz[4], gg[4], d[4];
        #pragma GCC unroll 4
        for (int j = 0; j < 4; j++) { zz[j] = z[j]; gg[j] = g[j]; d[j] = m0[j] + (m1[j] - m0[j]) * f; }
        #pragma GCC unroll 4
        for (int j = 0; j < 4; j++) x = t.ap(L.o[4 + j], (uint32_t)DIFF[j], x, 0.65f);
        float o[4];
        #pragma GCC unroll 4
        for (int j = 0; j < 4; j++) {
            zz[j] += a * (t.rdf(L.o[j], d[j]) - zz[j]);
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
OS_EFFECT(Series3Reverb)
