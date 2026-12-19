/* Ego: a blend compressor, after Wampler's Ego Compressor V2 (Volume, Sustain, Attack, Tone and Blend). Wampler
 * publishes no schematic, so this is built from what the pedal is documented to do, not from its components.
 * Volts throughout (1.0 = 1 V). It follows the structure of the SDK's example effects/ratt2.h (Open Stomp,
 * GPL-3.0), and is cheap: one detector, one divide and a soft ceiling per sample, with no oversampler (nothing
 * here clips hard).
 *
 *   compressed path  the signal driven by Sustain (0 to +24 dB), then pressed by a feed-forward sustainer: the
 *                    output is the driven signal divided by 1 + level / THRESHOLD, with the level from a peak
 *                    detector. Quiet signals come through at the full Sustain gain, so notes ring on; loud
 *                    ones are pressed toward THRESHOLD, whatever the input (no logs needed: the sustain comes
 *                    out of the division)
 *   Attack           the detector's rise time, 0.5 ms (fully counter-clockwise, fast) to 30 ms (clockwise, slow).
 *                    The release is fixed at 300 ms
 *   Blend            the parallel mix of the dry signal and the compressed path: all dry at zero, all compressed
 *                    at full. In between the pick attack comes from the dry side and the tail from the
 *                    compressed one, which is how it adds sustain without losing the attack
 *   Tone             global, after the mix: a high shelf from 2 kHz, 0 to +9 dB, bringing back the clarity and
 *                    jangle that compression takes off
 *   Volume           the output, -15 to +15 dB (not matched to bypass: Sustain and Blend change the level too)
 *   headroom         9 V: the compressed path swings about +-4 V before it flattens, softly (os::sat)
 *
 * (the 0.4 V threshold, the release, the two ends of Attack, the Sustain range and the Tone shelf are this
 * model's choices) */
#pragma once
#include "os/osfx.h"

struct Ego : os::Effect<Ego> {
    static constexpr os::Info info = os::Info{"Ego V2", os::Kind::Drive}.id("lib.ego").author("Open Stomp");
    os::Knob volume{"Volume", 0.0f, 1.0f, 0.3f};
    os::Knob sustain{"Sustain", 0.0f, 1.0f, 0.4f};
    os::Knob attack{"Attack", 0.0f, 1.0f, 0.5f};
    os::Knob tone{"Tone", 0.0f, 1.0f, 0.3f};
    os::Knob blend{"Blend", 0.0f, 1.0f, 0.5f};

    static constexpr float SUSTAIN_DB = 24.0f;                   /* Sustain at full */
    static constexpr float THRESHOLD = 0.4f;                     /* volts: where the compressor settles loud notes */
    static constexpr float ATTACK_MIN_MS = 0.5f;
    static constexpr float ATTACK_MAX_MS = 30.0f;
    static constexpr float RELEASE_MS = 300.0f;
    static constexpr float TONE_HZ = 2000.0f;
    static constexpr float TONE_DB = 9.0f;                       /* Tone at full */
    static constexpr float CEILING = 4.0f;                       /* volts */

    os::LowPass1 high;                                           /* (its high part is the Tone's shelf) */
    os::DcBlock dc;
    os::Smooth drive, mix, tone_g, out;                          /* (tone_g holds gain - 1) */
    float env = 0.0f;                                            /* the detector's level, volts */
    float attack_a = 0.01f, release_a = 0.0001f;                 /* per-sample coefficients, set below */

    void init(os::Host &)
    {
        high.set(TONE_HZ, fs());
        release_a = 1.0f / (1.0f + fs() * RELEASE_MS * 1e-3f);   /* (a one-pole's step: no exp needed) */
    }
    void reset()                                                 /* (switched on again) */
    {
        high.reset(); dc.reset(); drive.reset(); mix.reset(); tone_g.reset(); out.reset();
        env = 0.0f;
    }
    void knobs_changed()
    {
        drive.to(os::db_to_gain(os::lin(sustain, 0.0f, SUSTAIN_DB)));
        mix.to(os::lin(blend, 0.0f, 1.0f));
        tone_g.to(os::db_to_gain(os::lin(tone, 0.0f, TONE_DB)) - 1.0f);
        out.to(os::db_to_gain(os::lin(volume, -15.0f, 15.0f)));
        attack_a = 1.0f / (1.0f + fs() * os::lin(attack, ATTACK_MIN_MS, ATTACK_MAX_MS) * 1e-3f);
    }
    void block() { drive.glide(glide_k()); mix.glide(glide_k()); tone_g.glide(glide_k()); out.glide(glide_k()); }
    void run(const float *x, float *y, int n)
    {
        for (int i = 0; i < n; i++) {
            float k = frac(i);
            float v = x[i];
            float d = v * drive.at(k);
            float r = d < 0.0f ? -d : d;
            env += (r > env ? attack_a : release_a) * (r - env);
            float c = CEILING * os::sat(d / (1.0f + env * (1.0f / THRESHOLD)) * (1.0f / CEILING));
            float m = v + mix.at(k) * (c - v);                   /* dry and compressed, in parallel */
            y[i] = dc.tick(m + tone_g.at(k) * high.hp(m)) * out.at(k);
        }
    }
};
OS_EFFECT(Ego)
