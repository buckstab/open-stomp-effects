/* CompPlus: a JFET-style blend compressor with an expander/sustainer, after Keeley's Compressor Plus (Sustain,
 * Level, Blend and Tone, and a Single Coil/Humbucker release switch). Keeley publishes no schematic, so this is
 * built from what the pedal is documented to do, not from its components. Volts throughout (1.0 = 1 V). It follows
 * the structure of the SDK's example effects/ratt2.h (Open Stomp, GPL-3.0), and is cheap: one detector, one divide
 * and a soft ceiling per sample, with no oversampler (nothing here clips hard).
 *
 *   compressor   the signal driven by Sustain (0 to +30 dB), then pressed the way a JFET does it, as a variable
 *                attenuator: the output is the driven signal divided by 1 + level / THRESHOLD, with the level
 *                from a peak detector. Peaks are held down, and as a note fades the attenuation lets go, so the
 *                gain rises with it: the "adds more and more gain as notes fade out" of the sustainer (no logs
 *                needed: it comes out of the division). The attack is fixed and fast (1 ms)
 *   Pickup       the release switch: Humbucker, quick (120 ms), so each note keeps its definition; Single Coil,
 *                slower (350 ms), for a smoother tail on the plucky, quieter pickups
 *   Blend        the parallel mix of the dry signal and the compressor: all dry at zero, all compressed at full.
 *                In between the peaks and the pick's attack stay, and the sustain comes in behind them
 *   Tone         the Compressor Plus's recovery of the high harmonics compression takes off: a high shelf from
 *                3 kHz, 0 to +12 dB, after the mix
 *   Level        the output, -15 to +15 dB (not matched to bypass: Sustain and Blend change the level too)
 *   headroom     9 V: the compressor swings about +-4 V before it flattens, softly (os::sat)
 *
 * (the 0.4 V threshold, the attack and the two releases, the Sustain range and the Tone shelf are this model's
 * choices; which way each pickup's release goes is read from Keeley's own description) */
#pragma once
#include "os/osfx.h"

struct CompPlus : os::Effect<CompPlus> {
    static constexpr os::Info info = os::Info{"Comp+", os::Kind::Drive}.id("lib.compplus").author("Open Stomp");
	static constexpr const char *PICKUPS[2] = {"Single", "Humbucker"};
	
    os::Knob sustain{"Sustain", 0.0f, 1.0f, 0.4f};
    os::Knob level{"Level", 0.0f, 1.0f, 0.5f};
    os::Knob blend{"Blend", 0.0f, 1.0f, 0.5f};
    os::Knob tone{"Tone", 0.0f, 1.0f, 0.3f};
    os::Knob pickup{"Pickup", PICKUPS, 2, 0};				     /* below the middle: Single Coil; above: Humbucker */

    static constexpr float SUSTAIN_DB = 30.0f;                   /* Sustain at full */
    static constexpr float THRESHOLD = 0.4f;                     /* volts: where the compressor settles loud notes */
    static constexpr float ATTACK_MS = 1.0f;
    static constexpr float RELEASE_HUMBUCKER_MS = 120.0f;
    static constexpr float RELEASE_SINGLE_COIL_MS = 350.0f;
    static constexpr float TONE_HZ = 3000.0f;
    static constexpr float TONE_DB = 12.0f;                      /* Tone at full */
    static constexpr float CEILING = 4.0f;                       /* volts */

    os::LowPass1 high;                                           /* (its high part is the Tone's shelf) */
    os::DcBlock dc;
    os::Smooth drive, mix, tone_g, out;                          /* (tone_g holds gain - 1) */
    float env = 0.0f;                                            /* the detector's level, volts */
    float attack_a = 0.01f, release_a = 0.0001f;                 /* per-sample coefficients, set below */

    void init(os::Host &)
    {
        high.set(TONE_HZ, fs());
        attack_a = 1.0f / (1.0f + fs() * ATTACK_MS * 1e-3f);     /* (a one-pole's step: no exp needed) */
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
        out.to(os::db_to_gain(os::lin(level, -15.0f, 15.0f)));
        //bool humbucker = os::lin(pickup, 0.0f, 1.0f) > 0.5f;
        bool humbucker = pickup.index();
        float release_ms = humbucker ? RELEASE_HUMBUCKER_MS : RELEASE_SINGLE_COIL_MS;
        release_a = 1.0f / (1.0f + fs() * release_ms * 1e-3f);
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
OS_EFFECT(CompPlus)
