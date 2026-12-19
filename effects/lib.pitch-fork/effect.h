/* Pitch Fork: a polyphonic pitch shifter and harmonizer, after the Electro-Harmonix Pitch Fork (an 11-position Shift
 * knob, a three-way Mode switch and Blend). EHX publishes the intervals but not the algorithm, so the shifting is the
 * SDK's own two-head shifter (the one the Slo's octave uses), at the intervals EHX documents. Full scale is 1.0. It
 * follows the structure of the SDK's example effects/ratt2.h (Open Stomp, GPL-3.0): the whole signal passes through,
 * mono.
 *
 *   Shift   the 11 positions, the maximum interval of the transposition: D (a detune of 17 cents), m2, M2, M3, P4, P5,
 *           M6, m7, 1 Oct, 2 Oct and 3 Oct (1, 2, 4, 5, 7, 9, 10, 12, 24 and 36 semitones)
 *   Mode    Up: the notes go up by the interval. Down: they go down by it (D: 17 cents flat). Dual: two voices at once;
 *           the first is as in Up, the second is the "musically useful harmony" EHX lists for each setting:
 *             D      +17 cents and -17 cents (a three-guitar chorus at 50 % Blend)
 *             m2     m2 up, and a detune (17 cents) down
 *             M2     M2 up + M6 up        M3     M3 up + P5 up      P4     P4 up + P5 down
 *             P5     P5 up + 1 Oct down   M6     M6 up + P5 down    m7     m7 up + M6 up
 *             1 Oct  1 Oct up + 1 Oct down        2 Oct  2 Oct up + 1 Oct down      3 Oct  3 Oct up + 1 Oct down
 *           The two voices are added at -3 dB each
 *   Blend   dry to wet, as on the pedal: all dry at zero, 100 % wet at full
 *
 * Not modeled: the Latch and Momentary footswitch modes, the EXP jack, and the glissando between intervals (the pitch
 * changes the moment the knob does). The dry signal is not delayed to match the shifter's own delay, so a Blend in
 * the middle has a little of the comb of an uncompensated mix. The one thing here that EHX does not publish is the
 * second voice at D (this model's choice: -17 cents, the mirror of the first). Memory: the shifters' line. */
#pragma once
#include "os/osfx.h"

struct PitchFork : os::Effect<PitchFork> {
    static constexpr os::Info info = os::Info{"Pitch Fork", os::Kind::Drive}.id("lib.pitch-fork").author("Open Stomp");
    static constexpr const char *SHIFTS[11] = {"D", "m2", "M2", "M3", "P4", "P5", "M6", "m7", "1 Oct", "2 Oct", "3 Oct"};
    static constexpr const char *MODES[3] = {"Up", "Down", "Dual"};
    os::Knob shift_knob{"Shift", SHIFTS, 11, 8};
    os::Knob mode{"Mode", MODES, 3, 0};
    os::Knob blend{"Blend", 0.0f, 1.0f, 0.5f, os::Unit::Percent};

    /* the intervals, in cents: Up (Down is the same, below); and Dual's second voice */
    static constexpr float UP[11] = {17.0f, 100.0f, 200.0f, 400.0f, 500.0f, 700.0f, 900.0f, 1000.0f, 1200.0f, 2400.0f, 3600.0f};
    static constexpr float DUAL2[11] = {-17.0f, -17.0f, 900.0f, 700.0f, -700.0f, -1200.0f, -700.0f, 900.0f, -1200.0f,
                                        -1200.0f, -1200.0f};
    static constexpr float WINDOW = 2048.0f;                             /* the shifters' window, samples (43 ms at 48 kHz) */

    os::Ring ring;
    os::Shifter a, b;                                                    /* the voices: b only in Dual */
    os::Smooth blend_s;
    int voices = 1;

    void init(os::Host &h)
    {
        ring.init(h, 4096);
        a.set(1.0f, WINDOW);
        b.set(1.0f, WINDOW);
    }
    void reset()                                                         /* (switched on again) */
    {
        ring.clear();
        blend_s.reset();
    }
    void knobs_changed()
    {
        int idx = shift_knob.index(), m = mode.index();
        float c1 = (m == 1 ? -1.0f : 1.0f) * UP[idx];                    /* the first voice, or the only one */
        a.set(os::exp2(c1 * (1.0f / 1200.0f)), WINDOW);
        voices = m == 2 ? 2 : 1;
        if (voices == 2) b.set(os::exp2(DUAL2[idx] * (1.0f / 1200.0f)), WINDOW);
        blend_s.to(os::lin(blend, 0.0f, 1.0f));
    }
    void block() { blend_s.glide(glide_k()); }
    void run(const float *x, float *y, int n)
    {
        for (int i = 0; i < n; i++) {
            float v = x[i];
            ring.push(v);
            float w = a.tick(ring);
            if (voices == 2) w = (w + b.tick(ring)) * 0.70710678f;       /* -3 dB each */
            y[i] = v + blend_s.at(frac(i)) * (w - v);
        }
    }
};
OS_EFFECT(PitchFork)
