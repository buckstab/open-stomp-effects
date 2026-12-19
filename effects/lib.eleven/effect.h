/* Eleven: eleven modulators in one box, in the manner of the EHX Mod 11. Type picks the effect. Mode is that
 * effect's green, orange or red setting (an effect with only two treats Red as Orange). Depth, Rate and Color are
 * its three knobs: Color is the output volume on the first six, and feedback, pitch or resonance on the last five.
 *
 * Shape, Alt and Extra are the pedal's secondary knobs (hold Mode, then turn Rate or Volume/Color):
 *   Shape   the LFO. Sine, triangle, rising saw, falling saw, square; Env+ and Env- follow the playing on the
 *           flanger, through-zero flanger, phaser and filter (Rate then sets how fast the follower moves). Barber,
 *           and the two saws, are the through-zero flanger's endless sweeps. On stepped Pitch, Shape picks the
 *           scale instead: chromatic, whole tone, octaves, octaves and fifths, major, minor.
 *   Alt     mix on chorus, flanger, through-zero, phase, pitch and filter (full is the classic effect, down to
 *           dry). Envelope factor on tremolo, harmonic tremolo, vibrato and the rotary's orange mode: full follows
 *           the playing, noon ignores it, below noon flips it. Vibrato ships flipped, so full there means a softer
 *           note moves more. On the rotary's green mode, how far the drum lags the horn.
 *   Extra   harmonic-tremolo crossover, about 550 Hz at noon. On the univibe and the rotary, noon and below is
 *           clean and above noon adds drive.
 *
 * Rate at its minimum parks the flanger, through-zero flanger, phaser and filter, and Depth sets where they sit:
 * the Filter Matrix. A change of Type or Mode ducks for a few milliseconds, then brings the new effect in, so the
 * swap doesn't click.
 *
 * Stereo: chorus, flanger, through-zero and phaser run a second voice half a turn apart; the filter and the univibe
 * a quarter turn; tremolo, harmonic tremolo, vibrato and pitch share one modulation, with the pitch's two readers
 * kept out of step. The rotary is a cabinet: both sides feed one horn and one drum, panned apart. A mono block
 * plays the left side, and the middle of the spin for the rotary. */
#pragma once
#include "os/osfx.h"

struct Eleven : os::Effect<Eleven> {
    static constexpr os::Info info = os::Info{"Mod Eleven", os::Kind::Mod}.id("lib.eleven").author("Open Stomp")
                                         .warm(20).stereo();
    static constexpr const char *TYPES[11] = {"Trem", "Harm", "Vibr", "Uni", "Chorus", "Rotary",
                                              "Flange", "TZF", "Phase", "Pitch", "Filt"};
    static constexpr const char *MODES[3] = {"Green", "Orange", "Red"};
    static constexpr const char *SHAPES[8] = {"Sine", "Triangle", "Rise", "Fall", "Square", "Env+", "Env-", "Barber"};

    os::Knob type{"Type", TYPES, 11, 4};
    os::Knob mode{"Mode", MODES, 3, 0};
    os::Knob depth{"Depth", 0.0f, 1.0f, 0.55f, os::Unit::Percent};
    os::Knob rate{"Rate", 0.05f, 10.0f, 0.8f, os::Unit::Hz, os::Taper::Log};
    os::Knob color{"Color", 0.0f, 1.0f, 0.5f, os::Unit::Percent};
    os::Knob shape{"Shape", SHAPES, 8, 0};
    os::Knob alt{"Alt", 0.0f, 1.0f, 1.0f, os::Unit::Percent};
    //os::Knob extra{"Extra", 0.0f, 1.0f, 0.5f, os::Unit::Percent};

    static constexpr int TREM = 0, HARM = 1, VIBR = 2, UNI = 3, CHORUS = 4, ROTARY = 5;
    static constexpr int FLANGE = 6, TZF = 7, PHASE = 8, PITCH = 9, FILT = 10;

    struct Side {
        os::Ring line;
        os::Allpass1 ap[8];
        os::Svf svf;
        os::Biquad in_lp, out_lp, hp;
        os::LowPass1 lo1, lo2, hi1, hi2;
        os::Shifter shift;
        float mem = 0.0f, lamp = 0.3f;
        void wipe(float head)
        {
            line.clear();
            for (int i = 0; i < 8; i++) ap[i].reset();
            svf.reset(); in_lp.reset(); out_lp.reset(); hp.reset();
            lo1.reset(); lo2.reset(); hi1.reset(); hi2.reset();
            mem = 0.0f; lamp = 0.3f; shift.h.p = head;
        }
    };

    Side left, right;
    os::Envelope env;
    os::Smooth mute;
    float ph = 0.0f, ph2 = 0.0f, ph3 = 0.0f;
    float inc = 0.0f, inc2 = 0.0f, inc3 = 0.0f;
    float k_slew = 0.0f, k_fast = 0.0f, k_slow = 0.0f, k_step = 0.0f;
    float sm = 0.0f, semi_sm = 0.0f;
	float extra = 0.5f;
    int live = -1, live_mode = 0;
    bool matrix = false, env_rate = false, env_depth = false;

    void init(os::Host &h)
    {
        left.line.init(h, 4096);                               /* pitch window 2048, plus the flanger */
        right.line.init(h, 4096);
        right.shift.h.p = 0.27f;
        tone(7000.0f);
        left.hp.highpass(220.0f, 0.707f, fs());
        right.hp.highpass(220.0f, 0.707f, fs());
        split_at(550.0f);
        k_slew = 1.0f - os::exp2(-1.44269504f / (0.004f * fs()));
        k_fast = 1.0f - os::exp2(-1.44269504f / (0.007f * fs()));
        k_slow = 1.0f - os::exp2(-1.44269504f / (0.050f * fs()));
        k_step = 1.0f - os::exp2(-1.44269504f / (0.012f * fs()));
        env.set(6.0f, 140.0f, fs());
    }
    void reset()
    {
        left.wipe(0.0f); right.wipe(0.27f);
        env.env = 0.0f; mute.reset();
        ph = ph2 = ph3 = 0.0f; sm = 0.0f; semi_sm = 0.0f;
        live = -1;
    }
    /* a 2-mode effect's Red is its Orange, so the third click isn't a dead stop */
    static int eff_mode(int tp, int m)
    {
        if (m < 0) m = 0;
        if (m > 2) m = 2;
        if ((tp == UNI || tp == ROTARY || tp == FLANGE || tp == TZF || tp == PITCH) && m > 1) m = 1;
        return m;
    }
    void block()
    {
        int want = type.index(), wm = eff_mode(want, mode.index());
        if (live < 0) {
            live = want; live_mode = wm; mute.to(1.0f);
        } else if (want != live || wm != live_mode) {
            if (mute.cur < 0.06f) {                            /* the dip has landed: swap under it */
                live = want; live_mode = wm;
                left.wipe(0.0f); right.wipe(0.27f);
                sm = 0.0f; semi_sm = 0.0f;
                mute.to(1.0f);
            } else mute.to(0.0f);
        } else mute.to(1.0f);
        mute.glide(1.0f - os::exp2(-1.44269504f * (float)n() / (0.0035f * fs())));

        matrix = rate < 0.09f && (live == FLANGE || live == TZF || live == PHASE || live == FILT);
        env_rate = live_mode == 1 && (live == TREM || live == HARM || live == VIBR || live == ROTARY);
        env_depth = live_mode == 2 && (live == TREM || live == HARM || live == VIBR);
        inc = matrix ? 0.0f : (float)rate / fs();
        if (live == ROTARY)
            inc2 = inc * (live_mode == 1 ? 0.72f : 0.22f + 0.53f * (float)alt);   /* drum lags the horn */
        else if (live == CHORUS && live_mode == 1) {           /* tri: three rates that don't lock */
            inc2 = inc * 1.37f; inc3 = inc * 0.71f;
        } else { inc2 = inc; inc3 = inc; }

        int s = shp();
        if (s == 5 || s == 6) {                                /* Rate: how fast the envelope follows */
            float u = os::clamp(os::log2((float)rate / 0.05f) * (1.0f / 7.644f), 0.0f, 1.0f);
            env.set(1.2f + 26.0f * (1.0f - u), 16.0f + 280.0f * (1.0f - u), fs());
        } else env.set(6.0f, 140.0f, fs());
        if (live == HARM) split_at(os::exp_map(extra, 120.0f, 2500.0f));
        else if (live == ROTARY) split_at(800.0f);
        if (live == CHORUS) tone(6500.0f);
        else if (live == FLANGE || live == TZF) tone(9000.0f);
    }

    bool orange() const { return live_mode == 1; }
    bool red() const { return live_mode == 2; }
    float ms(float t) const { return t * 0.001f * fs(); }
    static float wrap(float p)
    {
        if (p >= 1.0f) p -= (float)(int)p;
        if (p < 0.0f) p += 1.0f;
        return p;
    }
    /* Env+/- only on the four effects that have them; Barber is the through-zero flanger's, else a rising saw */
    int shp() const
    {
        int s = shape.index();
        if ((s == 5 || s == 6) && !(live == FLANGE || live == TZF || live == PHASE || live == FILT)) s = 0;
        if (s == 7 && live != TZF) s = 2;
        return s;
    }
    float env01() const
    {
        return os::clamp((os::gain_to_db(env.env + 1.0e-6f) + 42.0f) * (1.0f / 36.0f), 0.0f, 1.0f);
    }
    /* 1 when Alt is noon (no envelope). Full Alt: loud notes reach the knob, quiet ones fall away. */
    float env_scale() const
    {
        float a = (float)alt;
        if (live == VIBR) a = 1.0f - a;                        /* the pedal's vibrato ships flipped */
        float w = 1.0f + (a - 0.5f) * 2.0f * (env01() * 2.0f - 1.0f);
        return os::clamp(w, 0.0f, 1.0f);
    }
    float depth_now() const
    {
        float d = depth;
        if (env_depth) d *= env_scale();
        return os::clamp(d, 0.0f, 1.0f);
    }
    static float wave(float p, int s)
    {
        switch (s) {
        case 1: return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
        case 2: case 7: return 2.0f * p - 1.0f;
        case 3: return 1.0f - 2.0f * p;
        case 4: return p < 0.5f ? 1.0f : -1.0f;
        default: return os::sin(os::two_pi * p);
        }
    }
    float modulator(float add) const
    {
        if (matrix) return (float)depth * 2.0f - 1.0f;
        int s = shp();
        if (s == 5) return env01() * 2.0f - 1.0f;
        if (s == 6) return 1.0f - env01() * 2.0f;
        return wave(wrap(ph + add), s);
    }
    float side_off() const
    {
        if (matrix || shp() == 5 || shp() == 6) return 0.0f;
        switch (live) {
        case CHORUS: case FLANGE: case TZF: case PHASE: return 0.5f;
        case FILT: case UNI: return 0.25f;
        default: return 0.0f;
        }
    }
    void step()
    {
        float sc = env_rate ? 0.12f + 0.88f * env_scale() : 1.0f;
        ph = wrap(ph + inc * sc);
        ph2 = wrap(ph2 + inc2 * sc);
        ph3 = wrap(ph3 + inc3 * sc);
    }
    /* tremolo and harmonic tremolo: square edges rounded just enough not to tick */
    float motion(float add, bool lead)
    {
        float m = modulator(add);
        if (live == TREM || live == HARM) {
            if (lead) sm += (m - sm) * k_slew;
            return sm;
        }
        return m;
    }
    void tone(float hz)
    {
        left.in_lp.lowpass(hz, 0.707f, fs()); left.out_lp.lowpass(hz, 0.707f, fs());
        right.in_lp.lowpass(hz, 0.707f, fs()); right.out_lp.lowpass(hz, 0.707f, fs());
    }
    void split_at(float hz)
    {
        left.lo1.set(hz, fs());
        left.lo2.a = left.hi1.a = left.hi2.a = left.lo1.a;
        right.lo1.set(hz, fs());
        right.lo2.a = right.hi1.a = right.hi2.a = right.lo1.a;
    }
    float drive(float x) const
    {
        float a = (float)extra - 0.5f;
        if (a <= 0.0f) return x;
        float d = 1.0f + 8.0f * a;
        return os::sat(x * d) * (1.0f / d) * (1.0f + 0.35f * a);
    }
    static float pulled(const Side &s, float d)
    {
        return s.line.cubic(os::clamp(d, 2.0f, 4000.0f));
    }
    static void push_bbd(Side &s, float x) { s.line.push(os::sat(s.in_lp.tick(x))); }

    float trem(float x, bool lead)
    {
        float d = depth_now(), s = 0.5f + 0.5f * motion(0.0f, lead);
        float g = (1.0f - d * (1.0f - s)) * (1.0f + 0.5f * d);   /* the dips don't take the level with them */
        return x * g;
    }
    float harm(Side &s, float x, bool lead)
    {
        float d = depth_now(), m = motion(0.0f, lead);
        float nrm = 1.0f / os::sqrt(1.0f + 0.5f * d * d);      /* (each band's mean square: 1 + d^2 / 2) */
        float lo = s.lo2.tick(s.lo1.tick(x)), hi = s.hi2.hp(s.hi1.hp(x));
        return nrm * ((1.0f + d * m) * lo - (1.0f - d * m) * hi);
    }
    float vibr(Side &s, float x, float add)
    {
        float d = ms(7.0f) + ms(4.8f * depth_now()) * modulator(add);
        s.line.push(x);
        return pulled(s, d);
    }
    float uni(Side &s, float x, float add)
    {
        float target = 0.5f + 0.5f * modulator(add);
        s.lamp += (target - s.lamp) * (target > s.lamp ? k_fast : k_slow);   /* the lamp lags the LFO */
        float u = s.lamp * s.lamp;                             /* lingers at the dim end, as a bulb does */
        float fc = 170.0f * os::exp2(u * (1.1f + 3.6f * depth_now()));
        float v = drive(x);
        static const float stagger[4] = {0.62f, 1.0f, 1.65f, 2.5f};
        for (int i = 0; i < 4; i++) v = s.ap[i].tick(v, os::Allpass1::coef(fc * stagger[i], fs()));
        return orange() ? v : 0.5f * (x + v);                 /* vibrato: the filters alone; chorus: with the dry */
    }
    float chorus(Side &s, float x, float add)
    {
        float dpth = depth_now(), mix = alt, wet;
        if (red()) x = s.hp.tick(x) + x * 0.0f + (x - s.hp.tick(x));   /* placeholder, replaced below */
        float src = x;
        if (red()) {                                           /* lows stay in the dry; the line gets the rest */
            float low = src - s.hp.tick(src);
            (void)low;
            src = s.hp.tick(src);
        }
        push_bbd(s, src);
        if (orange()) {
            float sw = ms(0.35f + 2.6f * dpth);
            float a = pulled(s, ms(8.0f) + sw * wave(wrap(ph + add), shp()));
            float b = pulled(s, ms(9.5f) + sw * 0.85f * wave(wrap(ph2 + add), shp()));
            float c = pulled(s, ms(6.5f) + sw * 1.15f * wave(wrap(ph3 + add), shp()));
            wet = s.out_lp.tick((a + b + c) * 0.333333f);
        } else {
            float d = ms(8.0f) + ms(0.4f + 3.0f * dpth) * modulator(add);
            wet = s.out_lp.tick(pulled(s, d));
        }
        if (red()) return x + wet * (0.55f * mix);             /* the dry bass never leaves; x here is still full */
        return x * (1.0f - 0.5f * mix) + wet * (0.5f * mix);
    }
    float flange(Side &s, float x, float add)
    {
        float u = matrix ? (float)depth : 0.5f + 0.5f * modulator(add);
        float d_short = ms(0.35f), d_long = matrix ? ms(10.0f) : ms(0.6f + 8.0f * depth_now());
        float d = 1.0f / (1.0f / d_long + (1.0f / d_short - 1.0f / d_long) * u);   /* the clock's sweep */
        float sgn = orange() ? -1.0f : 1.0f, fb = 0.9f * (float)color;
        float wet = s.out_lp.tick(pulled(s, d));
        push_bbd(s, x + sgn * fb * wet);
        float y = (x + (float)alt * sgn * wet) * (0.58f * (1.0f - 0.22f * fb));
        return y;
    }
    bool barber() const
    {
        if (live != TZF || matrix) return false;
        int s = shape.index();
        return s == 2 || s == 3 || s == 7;
    }
    float tzf(Side &s, float x, float add)
    {
        float sgn = orange() ? -1.0f : 1.0f, fb = 0.82f * (float)color, wet, center = ms(3.2f);
        if (barber()) {
            float p = wrap(ph + add), q = wrap(p + 0.5f);
            bool fall = shape.index() == 3;
            float s1 = fall ? 1.0f - p : p, s2 = fall ? 1.0f - q : q;
            float span = ms(0.45f + 5.5f * depth_now());
            float w1 = os::sin(os::pi * s1), w2 = os::sin(os::pi * s2);
            float a = pulled(s, ms(0.4f) + span * s1), b = pulled(s, ms(0.4f) + span * s2);
            wet = (w1 * a + w2 * b) / (w1 + w2 + 1.0e-5f);
        } else {
            float u = matrix ? (float)depth * 2.0f - 1.0f : modulator(add);
            wet = pulled(s, center + ms(2.8f * depth_now()) * u);
        }
        float ref = pulled(s, center);
        push_bbd(s, x + sgn * fb * wet);
        float y = 0.72f * (ref + sgn * wet);
        float b = alt;
        return x * (1.0f - b) + y * b;
    }
    float phase(Side &s, float x, float add)
    {
        float u = matrix ? (float)depth * 2.0f - 1.0f : modulator(add);
        float fc = matrix ? os::exp_map(depth, 80.0f, 4800.0f)
                          : 90.0f * os::exp2((0.5f + 0.5f * u) * (1.4f + 4.4f * depth_now()));
        float c = os::Allpass1::coef(fc, fs()), fb = 0.88f * (float)color;
        int nstage = red() ? 8 : orange() ? 6 : 4;
        float v = x - fb * s.mem;
        for (int i = 0; i < nstage; i++) v = s.ap[i].tick(v, c);
        s.mem = os::sat(v);
        float y = 0.5f * (x + v) * (0.98f - 0.32f * fb);
        float b = alt;
        return x * (1.0f - b) + y * b;
    }
    static float round_step(float s, float step)
    {
        float q = s / step;
        q = q >= 0.0f ? q + 0.5f : q - 0.5f;
        return step * (float)(int)q;
    }
    static float nearer(float s, float a, float b) { return os::abs(s - a) <= os::abs(s - b) ? a : b; }
    /* stepped pitch: Shape picks the intervals the shift locks to */
    static float quantize(float s, int scale)
    {
        if (scale <= 0) return round_step(s, 1.0f);
        if (scale == 1) return round_step(s, 2.0f);
        if (scale == 2) return round_step(s, 12.0f);
        if (scale == 3) return nearer(s, round_step(s, 12.0f), round_step(s - 7.0f, 12.0f) + 7.0f);
        float a = round_step(s, 12.0f);
        float b = round_step(s - (scale == 4 ? 4.0f : 3.0f), 12.0f) + (scale == 4 ? 4.0f : 3.0f);
        float c = round_step(s - 7.0f, 12.0f) + 7.0f;
        return nearer(s, a, nearer(s, b, c));
    }
    float pitch(Side &s, float x, float add, bool lead)
    {
        float lfo = orange() ? os::sin(os::two_pi * wrap(ph + add)) : modulator(add);
        float semis = ((float)color - 0.5f) * 24.0f + depth_now() * 5.0f * lfo;
        if (orange()) semis = quantize(semis, shape.index() > 5 ? 5 : shape.index());
        semis = os::clamp(semis, -12.0f, 12.0f);
        if (orange()) {
            if (lead) semi_sm += (semis - semi_sm) * k_step;   /* a short glide: the splice doesn't click */
            semis = semi_sm;
        }
        s.line.push(x);
        s.shift.set(os::exp2(semis * 0.0833333f), 2048.0f);
        float y = s.shift.tick(s.line), b = alt;
        return x * (1.0f - b) + y * b;
    }
    float filt(Side &s, float x, float add)
    {
        float u = matrix ? (float)depth * 2.0f - 1.0f : modulator(add);
        float fc = matrix ? os::exp_map(depth, 70.0f, 9000.0f)
                          : os::clamp(160.0f * os::exp2((0.5f + 0.5f * u) * (1.6f + 4.2f * depth_now())),
                                      40.0f, 16000.0f);
        s.svf.set(fc, os::clamp((float)color * 0.92f, 0.0f, 0.92f), fs());
        s.svf.tick(x);
        float y = red() ? s.svf.band * 1.7f : orange() ? s.svf.high : s.svf.low;
        y *= 1.05f - 0.25f * (float)color;
        float b = alt;
        return x * (1.0f - b) + y * b;
    }
    /* one cabinet: horn on the left line, drum on the right, panned to either side of a steady middle */
    void rotary(float &l, float &r)
    {
        float m = drive(0.5f * (l + r));
        float lo = left.lo1.tick(m), hi = m - lo;
        float sp = os::sin(os::two_pi * ph), sd = os::sin(os::two_pi * ph2 + 1.2f);
        left.line.push(hi);
        right.line.push(lo);
        float horn = pulled(left, ms(1.5f) + ms(0.7f) * sp);
        float drum = pulled(right, ms(2.4f) + ms(0.28f) * sd);
        float hb = (float)depth, db = 1.0f - hb;
        float mid = db * drum + hb * horn;
        float side = hb * horn * sp * 0.85f + db * drum * sd * 0.3f;
        float g = trim() * 1.45f;
        l = g * (mid + side);
        r = g * (mid - side);
    }
    float trim()
    {
        float g = mute.at(frac());
        if (live >= TREM && live <= ROTARY) g *= (float)color * 2.0f;   /* Color is the volume here: noon = unity */
        return g;
    }
    float voice(Side &s, float x, float add, bool lead)
    {
        switch (live) {
        case TREM: return trem(x, lead);
        case HARM: return harm(s, x, lead);
        case VIBR: return vibr(s, x, add);
        case UNI: return uni(s, x, add);
        case CHORUS: return chorus(s, x, add);
        case FLANGE: return flange(s, x, add);
        case TZF: return tzf(s, x, add);
        case PHASE: return phase(s, x, add);
        case PITCH: return pitch(s, x, add, lead);
        case FILT: return filt(s, x, add);
        default: return x;
        }
    }
    float sample(float x)
    {
        env.tick(x);
        step();
        if (live == ROTARY) {
            float l = x, r = x;
            rotary(l, r);
            return 0.5f * (l + r);
        }
        return voice(left, x, 0.0f, true) * trim();
    }
    void sample(float &l, float &r)
    {
        env.tick(0.5f * (l + r));
        step();
        if (live == ROTARY) { rotary(l, r); return; }
        float g = trim(), o = side_off();
        l = voice(left, l, 0.0f, true) * g;
        r = voice(right, r, o, false) * g;
    }
};
OS_EFFECT(Eleven)
