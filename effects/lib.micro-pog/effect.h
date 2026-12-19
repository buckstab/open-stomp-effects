/* Micro POG-inspired octave effect for Open Stomp.
 * Original granular time-domain octave approximation, not EHX's algorithm.
 * Independent +/-1 octave voices, with dry/sub/up volume controls.
 */
#pragma once
#include "os/osfx.h"

struct MicroPOG : os::Effect<MicroPOG> {
    static constexpr os::Info info = os::Info{"EHX Micro POG", os::Kind::Drive}
        .id("lib.micro-pog").author("Open Stomp");

    os::Knob dry{"Dry", 0.0f, 1.0f, 0.70f};
    os::Knob sub_octave{"Sub Octave", 0.0f, 1.0f, 0.35f};
    os::Knob octave_up{"Octave Up", 0.0f, 1.0f, 0.30f};

    // 4096 float samples = 16 KB, fixed memory; no heap allocation.
    static constexpr int SIZE = 4096;
    static constexpr int MASK = SIZE - 1;
    static constexpr float WINDOW = 2048.0f;
    static constexpr float BASE = 96.0f;
    float history[SIZE] = {};
    int write_pos = 0;
    float phase_down = 0.0f, phase_up = 0.0f;
    float smooth_dry = 0.70f, smooth_sub = 0.35f, smooth_up = 0.30f;

    static float triangular(float phase) {
        return phase < 0.5f ? 2.0f * phase : 2.0f * (1.0f - phase);
    }
    static float wrap(float phase) {
        if (phase >= 1.0f) phase -= 1.0f;
        if (phase < 0.0f) phase += 1.0f;
        return phase;
    }
    float read(float delay) const {
        // read from the PAST, linearly interpolating adjacent samples.
        float where = float(write_pos) - delay;
        if (where < 0.0f) where += float(SIZE);
        const int whole = static_cast<int>(where);
        const float frac_pos = where - float(whole);
        const float a = history[whole & MASK];
        const float b = history[(whole + 1) & MASK];
        return a + frac_pos * (b - a);
    }
    float voice(float phase) const {
        const float phase2 = wrap(phase + 0.5f);
        const float a = triangular(phase);
        const float b = triangular(phase2);
        // Crossfade two out-of-phase grains to hide delay resets.
        return a * read(BASE + WINDOW * phase)
             + b * read(BASE + WINDOW * phase2);
    }
    void init(os::Host &) { reset(); }
    void reset() {
        for (int i = 0; i < SIZE; ++i) history[i] = 0.0f;
        write_pos = 0;
        phase_down = phase_up = 0.0f;
        smooth_dry = float(dry);
        smooth_sub = float(sub_octave);
        smooth_up = float(octave_up);
    }
    void block() {} // Knobs are read directly during audio processing.

    void run(const float *x, float *y, int n) {
        const float target_dry = os::clamp(float(dry), 0.0f, 1.0f);
        const float target_sub = os::clamp(float(sub_octave), 0.0f, 1.0f);
        const float target_up = os::clamp(float(octave_up), 0.0f, 1.0f);
        for (int i = 0; i < n; ++i) {
            history[write_pos] = x[i];
            // Slow control smoothing avoids zipper noises at knob changes.
            smooth_dry += 0.003f * (target_dry - smooth_dry);
            smooth_sub += 0.003f * (target_sub - smooth_sub);
            smooth_up += 0.003f * (target_up - smooth_up);

            // Read speed = 1 - d(delay)/dt. Down => .5, Up => 2.
            // Down delay grows by 0.5 sample per tick, Up shrinks by 1.
            const float below = voice(phase_down);
            const float above = voice(phase_up);
            // Moderate wet voice compensation; monitor output headroom.
            y[i] = smooth_dry * x[i]
                 + 0.85f * smooth_sub * below
                 + 0.70f * smooth_up * above;
            phase_down = wrap(phase_down + 0.5f / WINDOW);
            phase_up = wrap(phase_up - 1.0f / WINDOW);
            write_pos = (write_pos + 1) & MASK;
        }
    }
};
OS_EFFECT(MicroPOG)
